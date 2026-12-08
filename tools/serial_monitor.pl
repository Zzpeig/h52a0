#!/usr/bin/perl
# serial_monitor.pl — 串口监听器，端口/波特率从 serial_cfg.txt 读取
# 默认 COM15 9600，日志写入 serial_log.txt。停止: touch serial_monitor.stop
use strict; use warnings;
use POSIX qw(:termios_h);
use IO::Select;

# Read config
my $port = 15; my $baud = 9600;
if (-f "serial_cfg.txt") {
    open(my $cfg, "<", "serial_cfg.txt");
    while (<$cfg>) { chomp; $port = $1 if /^port=(\d+)/; $baud = $1 if /^baud=(\d+)/; }
    close($cfg);
}
my $dev = "/dev/ttyS" . ($port - 1);
my $logfile  = "serial_log.txt";
my $stopfile = "serial_monitor.stop";
unlink $stopfile;

open(my $fh, "+<", $dev) or die "Cannot open COM$port: $!\n";
my $t = POSIX::Termios->new(); $t->getattr(fileno($fh));
$t->setcflag(CS8|CREAD|CLOCAL);
$t->setiflag(IGNBRK|IGNPAR);
$t->setoflag(0); $t->setlflag(0);
$t->setcc(VTIME,10); $t->setcc(VMIN,0);
eval { $t->setispeed(B9600); $t->setospeed(B9600); 1 } or do {
    $t->setispeed(13); $t->setospeed(13);
};
$t->setattr(fileno($fh), TCSANOW);

my $sel = IO::Select->new(); $sel->add($fh);
open(my $log, ">>", $logfile) or die;
$log->autoflush(1);

STDOUT->autoflush(1);
printf "[MONITOR] COM%d @ %dbps -> %s\n", $port, $baud, $logfile;
printf $log "=== START %s (COM%d %dbps) ===\n", scalar(localtime()), $port, $baud;

my $buf = "";
while (1) {
    last if -f $stopfile;
    if ($sel->can_read(0.1)) {
        my $tmp; my $n = sysread($fh, $tmp, 2048);
        if ($n) { $buf .= $tmp; }
        while ($buf =~ s/^(.*?[\r\n])//) {
            my $line = $1; $line =~ s/[\r\n]+$//;
            next unless $line =~ /\S/;
            my $ts = scalar(localtime());
            printf $log "[%s] %s\n", $ts, $line;
            printf "[%s] %s\n", $ts, $line;
        }
    }
}
unlink $stopfile;
close($fh); close($log);
printf "[MONITOR] COM%d stopped — Press Enter to close this window.\n", $port;
printf $log "=== STOP %s ===\n", scalar(localtime());
<STDIN>;
