var fs=require('fs');
var buf=fs.readFileSync('D:/下载/parafat.bin');
console.log('size:',buf.length,'bytes');
if(buf.length<8){console.log('too small');process.exit(1);}
var magic=buf.readUInt32LE(0);
console.log('magic: 0x'+magic.toString(16).toUpperCase(),magic===0x5A5A5A5A?'(OK)':'(BAD!)');
console.log('eraseCount:',buf.readUInt32LE(4));
// ID->名称映射：解析固件 allpara.h 的 #define
var names={};
try{
  var ah=fs.readFileSync('E:/H52A0_FreeRtos/User/allpara.h','utf8');
  ah.split(/\r?\n/).forEach(function(l){
    var m=l.match(/^#define\s+([A-Za-z_]\w*)\s+(\d+)\s*(?:\/\/(.*))?/);
    if(m)names[+m[2]]={name:m[1],cmt:(m[3]||'').trim()};
  });
}catch(e){console.log('(allpara.h not found, names skipped)')}
// 参数名表（来自 param_config.html 的 P() 定义，手工提取常用段）
var cn={1:'电流采样1A正增益',2:'电流1A负增益',5:'电流1A正零点',6:'电流1A负零点',9:'电压采样1增益',10:'电压采样1零点',
11:'电流2A正增益',12:'电流2A负增益',15:'电流2A正零点',16:'电流2A负零点',19:'电压2增益',20:'电压2零点',
21:'铅酸电池设置使能',22:'铅酸电池阈值',23:'铅酸电池延时',24:'电池1~4额定容量',25:'电池电流1~4显示',26:'电池分流器1~4',27:'浮均充参数',28:'测试电压下限',
29:'交流告警优先级',30:'直流告警优先级',31:'电池告警优先级',32:'模块告警优先级',33:'监控告警优先级',34:'开关告警优先级',
35:'交流电压阈值',36:'交流频率阈值',37:'温度阈值',38:'湿度阈值',39:'直流电压阈值',40:'告警使能位图',
41:'DI触发方式',42:'DI类型1~4',43:'DI类型5~8',44:'DI类型9~10',
45:'CH1下电/恢复电压',46:'CH1电量/容量',47:'CH1定时1',48:'CH1定时2',49:'CH1免责1',50:'CH1免责2',51:'CH1模式/延时',
52:'CH2下电/恢复电压',53:'CH2电量/容量',54:'CH2定时1',55:'CH2定时2',56:'CH2免责1',57:'CH2免责2',58:'CH2模式/延时',
59:'用户密码',60:'周期监控使能',61:'事件监控使能',62:'采样间隔',
64:'TCP连接使能',65:'TCP IP地址',66:'TCP端口',
67:'休眠带载率/唤醒率',68:'轮换/放电唤醒时间',69:'休眠使能/最小模块数',
70:'A/B相限功率',71:'C相限功率/负载率/效率',
79:'CH3下电/恢复电压',80:'CH3电量/容量',81:'CH3定时1',82:'CH3定时2',83:'CH3免责1',84:'CH3免责2',85:'CH3模式/延时',
86:'CH4下电/恢复电压',87:'CH4电量/容量',88:'CH4定时1',89:'CH4定时2',90:'CH4免责1',91:'CH4免责2',92:'CH4模式/延时',
93:'CH5下电/恢复电压',94:'CH5电量/容量',95:'CH5定时1',96:'CH5定时2',97:'CH5免责1',98:'CH5免责2',99:'CH5模式/延时',
100:'干接点规则1',101:'干接点规则2',102:'干接点规则3',103:'干接点规则4',104:'干接点规则5',105:'干接点规则6',106:'干接点规则7',107:'干接点规则8',108:'干接点规则9',109:'干接点规则10',110:'干接点规则11',111:'干接点规则12',112:'干接点规则13',113:'干接点规则14',114:'干接点规则15',115:'干接点规则16',
116:'干接点1常态电平',117:'干接点2常态电平',118:'干接点3常态电平',119:'干接点4常态电平',120:'干接点5常态电平',
121:'RN8209_1 A偏置',122:'RN8209_1 B偏置',123:'RN8209_1 U偏置',124:'RN8209_2 A偏置',125:'RN8209_2 B偏置',126:'RN8209_2 U偏置',127:'RN8209_1 IARMSOS',128:'RN8209_1 IBRMSOS',129:'RN8209_2 IARMSOS',130:'RN8209_2 IBRMSOS',
131:'周期均充周期',132:'周期均充使能',
134:'厂家名称段1',135:'厂家名称段2',136:'厂家名称段3',137:'厂家名称段4',138:'厂家名称段5',
139:'本机IP',140:'本机掩码',141:'本机网关',142:'trapIP-admin',143:'trapIP-USER1',144:'trapIP-USER2',145:'trapIP-USER3',146:'SNMP账户使能'};
function crc8(d){var c=0;for(var i=0;i<d.length;i++){c^=d[i];for(var j=0;j<8;j++){c=(c&0x80)?((c<<1)^0x07)&0xFF:(c<<1)&0xFF;}}return c;}
var vc=0,ic=0,es=false,recs=[];
for(var off=8;off+8<=buf.length;off+=8){
  if(es)break;
  if(buf[off]===0xFF&&buf[off+1]===0xFF){es=true;recs.push({end:off});break;}
  if(buf[off+7]!==0xFF){ic++;continue;}
  var pid=(buf[off]<<8)|buf[off+1];
  var v=buf.readUInt32LE(off+2);
  var c=crc8(buf.slice(off,off+6));
  if(c!==buf[off+6]){ic++;continue;}
  vc++;
  recs.push({id:pid,v:v});
}
console.log('valid:',vc,' invalid:',ic,es?('(end-marker @0x'+(recs.length&&recs[recs.length-1].end!==undefined?recs[recs.length-1].end.toString(16):'?')+')'):'(no end-marker)');
console.log('--- records ---');
recs.forEach(function(r){
  if(r.end!==undefined)return;
  var nm=cn[r.id]||(names[r.id]?names[r.id].name:('?'));
  var tag=(names[r.id]&&names[r.id].cmt)?('  //'+names[r.id].cmt):'';
  console.log('ID '+String(r.id).padStart(3)+'  0x'+(r.v>>>0).toString(16).toUpperCase().padStart(8,'0')+'  '+nm+tag);
});
