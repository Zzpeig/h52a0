// =============================================================================
//  SnmpCore.cs - fast SNMP v1/v2c GET core for SnmpPoll.ps1 (compiled at runtime
//  by Add-Type). Same protocol layout as the PowerShell version:
//    scalar OID : 1.3.6.1.4.1.61739.<branch>.1.1.<leaf>
//    table  OID : 1.3.6.1.4.1.61739.<branch>.1.1.<col>.<row>
//  Only standard .NET APIs (System.Net.Sockets) - no external packages.
// =============================================================================
using System;
using System.Collections.Generic;
using System.Net;
using System.Net.Sockets;
using System.Text;

public class SnmpCore
{
    private UdpClient udp;
    private IPEndPoint rxEp;
    private int timeoutMs = 250;
    private int retries = 1;
    private int version = 1;
    private string community = "public";

    public bool Open(string host, int port, int timeoutMs_, int retries_, int version_, string community_)
    {
        timeoutMs = timeoutMs_;
        retries = retries_;
        version = version_;
        community = community_ ?? "public";
        try
        {
            IPEndPoint dst = new IPEndPoint(IPAddress.Parse(host), port);
            udp = new UdpClient();
            udp.Client.ReceiveTimeout = timeoutMs;
            udp.Client.SendTimeout = timeoutMs;
            udp.Connect(dst);
            rxEp = new IPEndPoint(IPAddress.Any, 0);
            return true;
        }
        catch { return false; }
    }

    public void Close()
    {
        if (udp != null) { try { udp.Close(); } catch { } udp = null; }
    }

    // ------------------------------------------------------------- BER encode
    private static void AddTlv(List<byte> o, byte tag, byte[] val)
    {
        o.Add(tag);
        int n = val.Length;
        // NOTE: the old version only emitted the 1-byte long form (0x81),
        // so any message > 255 bytes had a broken length and the device
        // silently dropped it (looked like a "max 12 varbinds" limit).
        if (n < 0x80) o.Add((byte)n);
        else if (n <= 0xFF) { o.Add(0x81); o.Add((byte)n); }
        else { o.Add(0x82); o.Add((byte)(n >> 8)); o.Add((byte)(n & 0xFF)); }
        o.AddRange(val);
    }
    private static byte[] IntBytes(int v)
    {
        if (v < 0x80) return new byte[] { (byte)v };
        if (v < 0x8000) return new byte[] { (byte)(v >> 8), (byte)v };
        return new byte[] { (byte)(v >> 24), (byte)(v >> 16), (byte)(v >> 8), (byte)v };
    }
    private static byte[] OidBytes(string oid)
    {
        string[] p = oid.Split('.');
        List<byte> o = new List<byte>();
        o.Add((byte)(40 * int.Parse(p[0]) + int.Parse(p[1])));
        for (int i = 2; i < p.Length; i++)
        {
            int v = int.Parse(p[i]);
            if (v < 0x80) { o.Add((byte)v); }
            else
            {
                List<byte> t = new List<byte>();
                while (v > 0) { t.Insert(0, (byte)((v & 0x7F) | 0x80)); v >>= 7; }
                t[t.Count - 1] = (byte)(t[t.Count - 1] & 0x7F);
                o.AddRange(t);
            }
        }
        return o.ToArray();
    }
    private byte[] BuildGet(string oid, int reqId)
    {
        List<byte> vb = new List<byte>();
        AddTlv(vb, 0x06, OidBytes(oid));
        AddTlv(vb, 0x05, new byte[0]);
        List<byte> vbTlv = new List<byte>();          // VarBind  = SEQ{ OID, NULL }
        AddTlv(vbTlv, 0x30, vb.ToArray());
        List<byte> vbSeq = new List<byte>();          // VarBindList = SEQ{ VarBind }
        AddTlv(vbSeq, 0x30, vbTlv.ToArray());

        List<byte> pdu = new List<byte>();
        AddTlv(pdu, 0x02, IntBytes(reqId));
        AddTlv(pdu, 0x02, IntBytes(0));
        AddTlv(pdu, 0x02, IntBytes(0));
        pdu.AddRange(vbSeq);
        List<byte> pduTlv = new List<byte>();
        AddTlv(pduTlv, 0xA0, pdu.ToArray());

        List<byte> msg = new List<byte>();
        AddTlv(msg, 0x02, IntBytes(version));
        AddTlv(msg, 0x04, Encoding.ASCII.GetBytes(community));
        msg.AddRange(pduTlv);

        List<byte> outMsg = new List<byte>();
        AddTlv(outMsg, 0x30, msg.ToArray());
        return outMsg.ToArray();
    }

    // ------------------------------------------------------------- BER decode
    // walk into constructed TLVs, remember the last scalar (the varbind value)
    private static string ParseResponse(byte[] r, out int reqId)
    {
        reqId = -1;
        int pos = 0, scalarIdx = 0;
        byte lastTag = 0;
        int lastOff = 0, lastLen = 0;
        while (pos < r.Length)
        {
            byte t = r[pos++];
            int len = r[pos++];
            if ((len & 0x80) != 0)
            {
                int n = len & 0x7F; len = 0;
                for (int k = 0; k < n; k++) len = (len << 8) | r[pos++];
            }
            if ((t & 0x20) != 0) continue;                 // constructed -> descend
            if (scalarIdx == 2)                            // 3rd scalar = request-id
            {
                int v = 0;
                for (int k = 0; k < len; k++) v = (v << 8) | r[pos + k];
                reqId = v;
            }
            lastTag = t; lastOff = pos; lastLen = len;
            scalarIdx++;
            pos += len;
        }
        if (scalarIdx < 5) return "BAD-RESP";
        switch (lastTag)
        {
            case 0x02:
            case 0x41:
            case 0x43:
                {
                    long a = 0;
                    for (int k = 0; k < lastLen; k++) a = (a << 8) | r[lastOff + k];
                    return a.ToString();
                }
            case 0x04: return Encoding.ASCII.GetString(r, lastOff, lastLen);
            case 0x05: return "noSuchName";
            case 0x80: return "noSuchObject";
            default: return "TAG0x" + lastTag.ToString("X2");
        }
    }

    private string RecvMatch(int reqId)
    {
        for (;;)
        {
            byte[] r = udp.Receive(ref rxEp);
            int rid;
            string v = ParseResponse(r, out rid);
            LastRx = "want=" + reqId + " got=" + rid + " val=" + v + " len=" + r.Length;
            if (rid != reqId) continue;                    // stale reply of an older request
            return v;
        }
    }

    // ---------------------------------------------------------------- public
    public string LastError = "";
    public string LastRx = "";

    public string HexGet(string oid, int reqId)
    {
        byte[] p = BuildGet(oid, reqId);
        StringBuilder sb = new StringBuilder();
        foreach (byte b in p) sb.Append(b.ToString("X2")).Append(' ');
        return sb.ToString().Trim();
    }

    public string Get(string oid, int reqIdBase)
    {
        if (udp == null) return "NO-REPLY";
        for (int attempt = 0; attempt <= retries; attempt++)
        {
            int reqId = reqIdBase + attempt * 128;
            byte[] pkt = BuildGet(oid, reqId);
            try
            {
                udp.Send(pkt, pkt.Length);
                return RecvMatch(reqId);
            }
            catch (Exception ex)
            {
                LastError = ex.GetType().Name + ": " + ex.Message;
                if (ex is ObjectDisposedException || ex is InvalidOperationException) return "NO-REPLY";
            }
        }
        return "NO-REPLY";
    }

    // diagnostic: (A) fire n requests then collect n replies; (B) n sequential
    public string Burst(int n, string oid, out double devMs, out double toolMs)
    {
        devMs = 0; toolMs = 0;
        if (udp == null) return "link not open";
        StringBuilder sb = new StringBuilder();

        DateTime t0 = DateTime.Now;
        for (int i = 0; i < n; i++)
        {
            byte[] pkt = BuildGet(oid, 2000 + i);
            udp.Send(pkt, pkt.Length);
        }
        int sendMs = (int)(DateTime.Now - t0).TotalMilliseconds;

        int got = 0; int last = sendMs;
        List<int> gaps = new List<int>();
        while (got < n)
        {
            try
            {
                byte[] r = udp.Receive(ref rxEp);
                int rid;
                ParseResponse(r, out rid);
                int now = (int)(DateTime.Now - t0).TotalMilliseconds;
                gaps.Add(now - last); last = now; got++;
            }
            catch { break; }
        }
        int burstTotal = (int)(DateTime.Now - t0).TotalMilliseconds;
        double avgGap = got > 0 ? (double)(burstTotal - sendMs) / got : 0;

        DateTime t1 = DateTime.Now;
        int ok = 0;
        for (int i = 0; i < n; i++)
        {
            if (Get(oid, 2000 + i) != "NO-REPLY") ok++;
        }
        int seqMs = (int)(DateTime.Now - t1).TotalMilliseconds;
        double seqPer = ok > 0 ? (double)seqMs / ok : 0;

        devMs = avgGap; toolMs = seqPer - avgGap;
        sb.AppendLine("BURST diagnostic  oid=" + oid + "  n=" + n);
        sb.AppendLine(string.Format("  (A) burst     : send={0}ms total={1}ms replies={2}/{3} avg gap={4:F1}ms  [= device period]",
                                    sendMs, burstTotal, got, n, avgGap));
        if (gaps.Count > 0)
        {
            int mn = int.MaxValue, mx = 0;
            foreach (int g in gaps) { if (g < mn) mn = g; if (g > mx) mx = g; }
            sb.AppendLine(string.Format("                  gap min={0}ms max={1}ms", mn, mx));
        }
        sb.AppendLine(string.Format("  (B) sequential: total={0}ms ok={1}/{2} per item={3:F1}ms  [= device latency + tool overhead]",
                                    seqMs, ok, n, seqPer));
        sb.AppendLine(string.Format("  => device share ~ {0:F1} ms ; tool overhead ~ {1:F1} ms", avgGap, seqPer - avgGap));
        return sb.ToString();
    }

    // ------------------------------------------------- GETNEXT / subtree walk
    // Added for NMS-compatibility testing: a real NMS discovers data with
    // GETNEXT (walk), not with exact GETs, so this exercises that path.
    // Nothing above this line was modified, so SnmpPoll.ps1 behaviour is unchanged.
    private byte[] BuildGetNext(string oid, int reqId)
    {
        List<byte> vb = new List<byte>();
        AddTlv(vb, 0x06, OidBytes(oid));
        AddTlv(vb, 0x05, new byte[0]);
        List<byte> vbTlv = new List<byte>();
        AddTlv(vbTlv, 0x30, vb.ToArray());
        List<byte> vbSeq = new List<byte>();
        AddTlv(vbSeq, 0x30, vbTlv.ToArray());

        List<byte> pdu = new List<byte>();
        AddTlv(pdu, 0x02, IntBytes(reqId));
        AddTlv(pdu, 0x02, IntBytes(0));
        AddTlv(pdu, 0x02, IntBytes(0));
        pdu.AddRange(vbSeq);
        List<byte> pduTlv = new List<byte>();
        AddTlv(pduTlv, 0xA1, pdu.ToArray());          // 0xA1 = GetNextRequest-PDU

        List<byte> msg = new List<byte>();
        AddTlv(msg, 0x02, IntBytes(version));
        AddTlv(msg, 0x04, Encoding.ASCII.GetBytes(community));
        msg.AddRange(pduTlv);

        List<byte> outMsg = new List<byte>();
        AddTlv(outMsg, 0x30, msg.ToArray());
        return outMsg.ToArray();
    }

    private static string DottedOid(byte[] r, int off, int len)
    {
        if (len <= 0) return "?";
        int end = off + len;
        StringBuilder sb = new StringBuilder();
        sb.Append(r[off] / 40).Append('.').Append(r[off] % 40);
        int i = off + 1;
        while (i < end)
        {
            long v = 0;
            while (i < end)
            {
                byte b = r[i++];
                v = (v << 7) | (uint)(b & 0x7F);
                if ((b & 0x80) == 0) break;
            }
            sb.Append('.').Append(v);
        }
        return sb.ToString();
    }

    private static string ValueText(byte[] r, int off, int len, byte tag)
    {
        switch (tag)
        {
            case 0x02: case 0x41: case 0x42: case 0x43: case 0x46:
                {
                    long a = 0;
                    for (int k = 0; k < len; k++) a = (a << 8) | r[off + k];
                    return a.ToString();
                }
            case 0x04: return Encoding.ASCII.GetString(r, off, len);
            case 0x05: return "noSuchName";
            case 0x06: return DottedOid(r, off, len);   // value that is itself an OID
            case 0x80: return "noSuchObject";
            case 0x81: return "noSuchInstance";
            case 0x82: return "endOfMibView";
            default: return "TAG0x" + tag.ToString("X2");
        }
    }

    // returns "oid|value|errStatus" of the LAST varbind in the reply
    private static string ParseVarbind(byte[] r, out int reqId)
    {
        reqId = -1;
        int errStatus = -1;
        string oid = "?";
        string val = "?";
        bool oidSet = false;
        int idx = 0, pos = 0;
        while (pos < r.Length)
        {
            byte t = r[pos++];
            int len = r[pos++];
            if ((len & 0x80) != 0)
            {
                int n = len & 0x7F; len = 0;
                for (int k = 0; k < n; k++) len = (len << 8) | r[pos++];
            }
            if ((t & 0x20) != 0) continue;      // constructed: descend into it (do NOT skip len)
            if (idx == 2) { int v = 0; for (int k = 0; k < len; k++) v = (v << 8) | r[pos + k]; reqId = v; }
            else if (idx == 3) { int v = 0; for (int k = 0; k < len; k++) v = (v << 8) | r[pos + k]; errStatus = v; }
            // The FIRST OID scalar is the varbind name; a later 0x06 is an OID *value*
            // (e.g. sysObjectID). Treating the value as the name made Walk() chase it.
            if (t == 0x06 && !oidSet) { oid = DottedOid(r, pos, len); oidSet = true; }
            else val = ValueText(r, pos, len, t);
            idx++;
            pos += len;
        }
        return oid + "|" + val + "|" + errStatus;
    }

    private byte[] RecvVarbind(int reqId)
    {
        for (;;)
        {
            byte[] r = udp.Receive(ref rxEp);
            int rid;
            ParseVarbind(r, out rid);
            if (rid == reqId) return r;
        }
    }

    // Walk a subtree with GETNEXT. One "oid  =  value" line per item, then a
    // final "stop: ..." line. Detects: timeout, error-status, end-of-view,
    // leaving the subtree, and "no progress" (the classic infinite-loop bug).
    public string Walk(string root, int maxItems, int reqIdBase)
    {
        if (udp == null) return "link not open";
        StringBuilder sb = new StringBuilder();
        string cur = root;
        for (int n = 0; n < maxItems; n++)
        {
            int reqId = reqIdBase + n;
            byte[] pkt = BuildGetNext(cur, reqId);
            byte[] r;
            try { udp.Send(pkt, pkt.Length); r = RecvVarbind(reqId); }
            catch (Exception ex)
            {
                sb.AppendLine("stop: NO-REPLY/timeout at " + cur + " (" + ex.GetType().Name + ")");
                return sb.ToString();
            }
            string[] f = ParseVarbind(r, out reqId).Split('|');
            string oid = f[0]; string val = f[1]; string err = f[2];
            if (err != "0") { sb.AppendLine("stop: errStatus=" + err + " for " + cur); return sb.ToString(); }
            if (val == "endOfMibView" || val == "noSuchObject" || val == "noSuchInstance")
            {
                sb.AppendLine("stop: " + val + " (asked " + cur + ", " + n + " items collected)");
                return sb.ToString();
            }
            if (oid == cur) { sb.AppendLine("stop: NO PROGRESS, same oid returned: " + oid); return sb.ToString(); }
            if (!(oid == root || oid.StartsWith(root + ".")))
            {
                sb.AppendLine("stop: left subtree -> " + oid + " = " + val + " (" + n + " items collected)");
                return sb.ToString();
            }
            sb.AppendLine(oid + "  =  " + val);
            cur = oid;
        }
        sb.AppendLine("stop: reached maxItems=" + maxItems + " (not an error)");
        return sb.ToString();
    }

    // Send a GetNext without waiting - lets ListenRaw() show whatever comes back.
    public string SendGetNextOnce(string oid, int reqId)
    {
        if (udp == null) return "link not open";
        byte[] pkt = BuildGetNext(oid, reqId);
        udp.Send(pkt, pkt.Length);
        return "TX reqId=" + reqId + " len=" + pkt.Length;
    }

    // Raw listen: print EVERY datagram received in the window, with no
    // request-id filtering. A reply that Walk() rejects as "timeout" shows up
    // here, which tells us whether the device stayed silent or sent something
    // we failed to match.
    public string ListenRaw(int windowMs)
    {
        if (udp == null) return "link not open";
        DateTime t0 = DateTime.Now;
        StringBuilder sb = new StringBuilder();
        int n = 0;
        while ((DateTime.Now - t0).TotalMilliseconds < windowMs)
        {
            try
            {
                udp.Client.ReceiveTimeout = 200;
                byte[] r = udp.Receive(ref rxEp);
                int rid;
                string parsed = ParseVarbind(r, out rid);
                n++;
                sb.AppendLine("RX[" + n + "] len=" + r.Length + " from " + rxEp.ToString() + "  parsed=" + parsed + "  reqId=" + rid);
                sb.AppendLine("  " + BitConverter.ToString(r).Replace("-", " "));
            }
            catch { }
        }
        if (n == 0) sb.AppendLine("RX: NOTHING received in " + windowMs + " ms");
        else sb.AppendLine("RX: " + n + " datagram(s)");
        return sb.ToString();
    }

    // ============================================================ NMS test cases
    // 1) one GET packet carrying many varbinds
    // 2) one GETNEXT packet carrying many varbinds
    // 3) GETBULK (needs SNMPv2c / v3)
    // All additive: nothing above this line was changed.
    private static int IntVal(byte[] r, int off, int len)
    {
        int v = 0;
        for (int k = 0; k < len; k++) v = (v << 8) | r[off + k];
        return v;
    }

    private static void AddVarbind(List<byte> vbSeq, string oid)
    {
        List<byte> one = new List<byte>();
        AddTlv(one, 0x06, OidBytes(oid));
        AddTlv(one, 0x05, new byte[0]);
        List<byte> vb = new List<byte>();
        AddTlv(vb, 0x30, one.ToArray());
        byte[] tmp = vb.ToArray();
        // append this varbind into the list sequence
        vbSeq.AddRange(tmp);
    }

    private byte[] BuildPdu(string[] oids, byte pduTag, int reqId, int extraA, int extraB)
    {
        List<byte> vbSeq = new List<byte>();
        foreach (string o in oids) AddVarbind(vbSeq, o);
        List<byte> vbList = new List<byte>();
        AddTlv(vbList, 0x30, vbSeq.ToArray());

        List<byte> pdu = new List<byte>();
        AddTlv(pdu, 0x02, IntBytes(reqId));
        if (pduTag == 0xA5)
        {
            // RFC3416 BulkPDU ::= SEQUENCE { request-id, non-repeaters,
            //                                 max-repetitions, variable-bindings }
            // NOTE: GetBulk has NO error-status / error-index fields.
            AddTlv(pdu, 0x02, IntBytes(extraA));     // non-repeaters
            AddTlv(pdu, 0x02, IntBytes(extraB));     // max-repetitions
        }
        else
        {
            AddTlv(pdu, 0x02, IntBytes(0));          // error-status
            AddTlv(pdu, 0x02, IntBytes(0));          // error-index
        }
        pdu.AddRange(vbList);
        List<byte> pduTlv = new List<byte>();
        AddTlv(pduTlv, pduTag, pdu.ToArray());

        List<byte> msg = new List<byte>();
        AddTlv(msg, 0x02, IntBytes(version));
        AddTlv(msg, 0x04, Encoding.ASCII.GetBytes(community));
        msg.AddRange(pduTlv);

        List<byte> outMsg = new List<byte>();
        AddTlv(outMsg, 0x30, msg.ToArray());
        return outMsg.ToArray();
    }

    // collect EVERY varbind of the reply (not just the last one)
    private static List<string> ParseAllVarbinds(byte[] r, out int reqId, out int errStatus)
    {
        List<string> list = new List<string>();
        reqId = -1; errStatus = -1;
        string curOid = null;
        int idx = 0, pos = 0;
        while (pos < r.Length)
        {
            byte t = r[pos++];
            int len = r[pos++];
            if ((len & 0x80) != 0)
            {
                int n = len & 0x7F; len = 0;
                for (int k = 0; k < n; k++) len = (len << 8) | r[pos++];
            }
            if ((t & 0x20) != 0) continue;
            if (idx == 2) reqId = IntVal(r, pos, len);
            else if (idx == 3) errStatus = IntVal(r, pos, len);
            else if (idx >= 5)   // 0=ver 1=comm 2=reqId 3=errStatus 4=errIndex, then varbinds
            {
                if (t == 0x06 && curOid == null) curOid = DottedOid(r, pos, len);
                else
                {
                    list.Add(curOid + " = " + ValueText(r, pos, len, t));
                    curOid = null;
                }
            }
            idx++;
            pos += len;
        }
        return list;
    }

    private string SendAndParse(byte[] pkt, int reqId, out int errStatus, out int rxLen)
    {
        errStatus = -1; rxLen = 0;
        try { udp.Send(pkt, pkt.Length); } catch (Exception ex) { return "SEND-FAIL (" + ex.GetType().Name + ")"; }
        byte[] r;
        try { r = RecvVarbind(reqId); } catch (Exception ex) { return "NO-REPLY/timeout (" + ex.GetType().Name + ")"; }
        rxLen = r.Length;
        int rid;
        List<string> list = ParseAllVarbinds(r, out rid, out errStatus);
        StringBuilder sb = new StringBuilder();
        foreach (string s in list) sb.AppendLine("   " + s);
        return sb.ToString();
    }

    public string GetMulti(string[] oids, int reqId)
    {
        if (udp == null) return "link not open";
        byte[] pkt = BuildPdu(oids, 0xA0, reqId, 0, 0);
        int err, rxLen;
        string body = SendAndParse(pkt, reqId, out err, out rxLen);
        StringBuilder sb = new StringBuilder();
        sb.AppendLine(string.Format("GET   : {0} varbinds in, tx={1}B, rx={2}B, errStatus={3}", oids.Length, pkt.Length, rxLen, err));
        sb.Append(body);
        return sb.ToString();
    }

    public string GetNextMulti(string[] oids, int reqId)
    {
        if (udp == null) return "link not open";
        byte[] pkt = BuildPdu(oids, 0xA1, reqId, 0, 0);
        int err, rxLen;
        string body = SendAndParse(pkt, reqId, out err, out rxLen);
        StringBuilder sb = new StringBuilder();
        sb.AppendLine(string.Format("GETNEXT: {0} varbinds in, tx={1}B, rx={2}B, errStatus={3}", oids.Length, pkt.Length, rxLen, err));
        sb.Append(body);
        return sb.ToString();
    }

    public string GetBulk(string[] oids, int nonRepeaters, int maxRepetitions, int reqId)
    {
        if (udp == null) return "link not open";
        byte[] pkt = BuildPdu(oids, 0xA5, reqId, nonRepeaters, maxRepetitions);
        int err, rxLen;
        string body = SendAndParse(pkt, reqId, out err, out rxLen);
        StringBuilder sb = new StringBuilder();
        sb.AppendLine(string.Format("GETBULK: {0} roots, non-rep={1}, max-rep={2}, tx={3}B, rx={4}B, errStatus={5}",
                                    oids.Length, nonRepeaters, maxRepetitions, pkt.Length, rxLen, err));
        sb.Append(body);
        return sb.ToString();
    }

    // ------------------------------------------------------------------- SET
    // Appended for the RFC 3418 community-counter tests (11.3/11.4/11.5).
    // Nothing above this line was modified. A SET carrying the wrong community
    // is dropped in silence by the device, so "NO-REPLY/timeout" is a valid
    // (and expected) outcome here, not a tool failure.
    public string SetInt(string oid, int value, int reqId)
    {
        if (udp == null) return "link not open";
        byte[] pkt = BuildSetInt(oid, value, reqId);
        int err, rxLen;
        string body = SendAndParse(pkt, reqId, out err, out rxLen);
        StringBuilder sb = new StringBuilder();
        sb.AppendLine(string.Format("SET   : oid={0} val={1}, tx={2}B, rx={3}B, errStatus={4}",
                                    oid, value, pkt.Length, rxLen, err));
        sb.Append(body);
        return sb.ToString();
    }

    private byte[] BuildSetInt(string oid, int value, int reqId)
    {
        List<byte> vb = new List<byte>();
        AddTlv(vb, 0x06, OidBytes(oid));              // VarBind = SEQ{ OID, INTEGER }
        AddTlv(vb, 0x02, IntBytes(value));
        List<byte> vbTlv = new List<byte>();
        AddTlv(vbTlv, 0x30, vb.ToArray());
        List<byte> vbSeq = new List<byte>();          // VarBindList = SEQ{ VarBind }
        AddTlv(vbSeq, 0x30, vbTlv.ToArray());

        List<byte> pdu = new List<byte>();
        AddTlv(pdu, 0x02, IntBytes(reqId));
        AddTlv(pdu, 0x02, IntBytes(0));
        AddTlv(pdu, 0x02, IntBytes(0));
        pdu.AddRange(vbSeq);
        List<byte> pduTlv = new List<byte>();
        AddTlv(pduTlv, 0xA3, pdu.ToArray());          // 0xA3 = SetRequest-PDU

        List<byte> msg = new List<byte>();
        AddTlv(msg, 0x02, IntBytes(version));
        AddTlv(msg, 0x04, Encoding.ASCII.GetBytes(community));
        msg.AddRange(pduTlv);

        List<byte> outMsg = new List<byte>();
        AddTlv(outMsg, 0x30, msg.ToArray());
        return outMsg.ToArray();
    }
}
