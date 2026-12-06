#pragma once

#include <Arduino.h>

static const char WEB_PAGE_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>X9D S.Port 遥测桥接</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--bd:#334155;--tx:#f1f5f9;--sub:#94a3b8;--acc:#38bdf8;--ok:#22c55e;--warn:#f59e0b;--bad:#ef4444}
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--tx);padding:12px;max-width:760px;margin:0 auto;font-size:14px}
header{display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;margin-bottom:10px}
h1{font-size:18px;font-weight:700}
.badges{display:flex;gap:6px;flex-wrap:wrap}
.badge{font-size:12px;padding:3px 8px;border-radius:999px;background:var(--card);border:1px solid var(--bd);color:var(--sub)}
.badge.ok{border-color:var(--ok);color:var(--ok)}
.badge.warn{border-color:var(--warn);color:var(--warn)}
.badge.bad{border-color:var(--bad);color:var(--bad)}
.tabs{display:flex;gap:8px;margin-bottom:12px}
.tab{flex:1;padding:9px;border-radius:8px;border:1px solid var(--bd);background:var(--card);color:var(--sub);font-weight:600;cursor:pointer;text-align:center}
.tab.active{background:var(--acc);color:#0f172a;border-color:var(--acc)}
.panel{display:none}.panel.active{display:block}
.stats{display:flex;gap:12px;flex-wrap:wrap;font-size:12px;color:var(--sub);background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:8px 12px;margin-bottom:10px}
.sec{font-size:12px;color:var(--acc);font-weight:600;margin:10px 0 6px;letter-spacing:.5px}
.grid{display:grid;grid-template-columns:repeat(2,1fr);gap:8px}
@media(min-width:520px){.grid{grid-template-columns:repeat(3,1fr)}}
.card{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:10px}
.card.wide{grid-column:span 2}
@media(min-width:520px){.card.wide{grid-column:span 3}}
.lbl{font-size:12px;color:var(--sub);margin-bottom:3px}
.val{font-size:20px;font-weight:700;font-variant-numeric:tabular-nums}
.unit{font-size:12px;color:var(--sub);margin-left:3px;font-weight:400}
.cells{display:flex;flex-wrap:wrap;gap:6px;margin-top:4px}
.cell{font-size:12px;padding:2px 6px;border-radius:6px;background:#0f172a;border:1px solid var(--bd)}
form{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:14px;display:flex;flex-direction:column;gap:11px}
.row{display:flex;flex-direction:column;gap:4px}
label{font-size:13px;color:var(--sub)}
input,select{width:100%;padding:9px 10px;border-radius:8px;border:1px solid var(--bd);background:#0f172a;color:var(--tx);font-size:14px}
.chk{display:flex;align-items:center;gap:8px}
.chk input{width:auto;transform:scale(1.2)}
button.save{padding:11px;border-radius:8px;border:none;background:var(--acc);color:#0f172a;font-size:15px;font-weight:700;cursor:pointer;margin-top:4px}
.msg{font-size:13px;text-align:center;min-height:18px;color:var(--ok)}
</style>
</head>
<body>
<header>
  <h1>X9D S.Port 遥测桥接</h1>
  <div class="badges">
    <span id="wsSt" class="badge bad">WS 未连接</span>
    <span id="tmSt" class="badge warn">等待遥测</span>
    <span id="invSt" class="badge">正向</span>
  </div>
</header>

<div class="tabs">
  <button class="tab active" onclick="showTab(0)">实时遥测</button>
  <button class="tab" onclick="showTab(1)">系统设置</button>
</div>

<div id="p0" class="panel active">
  <div class="stats">
    <span>有效帧: <b id="sFrames">0</b></span>
    <span>CRC错误: <b id="sCrc">0</b></span>
    <span>延迟: <b id="sAge">-</b></span>
  </div>

  <div class="sec">链路与接收机</div>
  <div class="grid">
    <div class="card"><div class="lbl">信号强度 RSSI</div><div class="val"><span id="vRssi">--</span><span class="unit">dB</span></div></div>
    <div class="card"><div class="lbl">接收机电压 RxBt</div><div class="val"><span id="vRxbt">--</span><span class="unit">V</span></div></div>
    <div class="card"><div class="lbl">驻波比 SWR</div><div class="val"><span id="vSwr">--</span></div></div>
    <div class="card"><div class="lbl">模拟口 A1</div><div class="val"><span id="vA1">--</span><span class="unit">V</span></div></div>
    <div class="card"><div class="lbl">模拟口 A2</div><div class="val"><span id="vA2">--</span><span class="unit">V</span></div></div>
    <div class="card"><div class="lbl">剩余电量 Fuel</div><div class="val"><span id="vFuel">--</span><span class="unit">%</span></div></div>
  </div>

  <div class="sec">动力电池</div>
  <div class="grid">
    <div class="card"><div class="lbl">总电压 VFAS</div><div class="val"><span id="vVfas">--</span><span class="unit">V</span></div></div>
    <div class="card"><div class="lbl">电流 Curr</div><div class="val"><span id="vCurr">--</span><span class="unit">A</span></div></div>
    <div class="card"><div class="lbl">电芯总压 Cells</div><div class="val"><span id="vCellsTot">--</span><span class="unit">V</span></div></div>
    <div class="card wide"><div class="lbl">单片电芯电压</div><div id="vCells" class="cells"><span style="color:var(--sub)">暂无数据</span></div></div>
  </div>

  <div class="sec">高度 / 速度 / 温度</div>
  <div class="grid">
    <div class="card"><div class="lbl">高度 Alt</div><div class="val"><span id="vAlt">--</span><span class="unit">m</span></div></div>
    <div class="card"><div class="lbl">升降速度 VSpd</div><div class="val"><span id="vVspd">--</span><span class="unit">m/s</span></div></div>
    <div class="card"><div class="lbl">转速 RPM</div><div class="val"><span id="vRpm">--</span></div></div>
    <div class="card"><div class="lbl">温度1 Tmp1</div><div class="val"><span id="vTmp1">--</span><span class="unit">°C</span></div></div>
    <div class="card"><div class="lbl">温度2 Tmp2</div><div class="val"><span id="vTmp2">--</span><span class="unit">°C</span></div></div>
  </div>

  <div class="sec">GPS 定位</div>
  <div class="grid">
    <div class="card wide"><div class="lbl">经纬度 (Lat / Lon)</div><div class="val" style="font-size:16px" id="vGps">--</div></div>
    <div class="card"><div class="lbl">GPS 高度</div><div class="val"><span id="vGpsAlt">--</span><span class="unit">m</span></div></div>
    <div class="card"><div class="lbl">地速 GSpd</div><div class="val"><span id="vGspd">--</span><span class="unit">km/h</span></div></div>
    <div class="card"><div class="lbl">航向 Hdg</div><div class="val"><span id="vHdg">--</span><span class="unit">°</span></div></div>
  </div>
</div>

<div id="p1" class="panel">
  <form id="cfgForm" onsubmit="return saveCfg(event)">
    <div class="row">
      <label>工作模式</label>
      <select name="mode" id="fMode">
        <option value="0">仅 WiFi</option>
        <option value="1">仅 BLE 蓝牙</option>
        <option value="2">WiFi + BLE 同时开启</option>
      </select>
    </div>
    <div class="row">
      <label>UART 波特率 (默认 57600)</label>
      <input type="number" name="baud" id="fBaud" min="1200" max="2000000" required>
    </div>
    <div class="row">
      <label>串口信号反相</label>
      <select name="invert" id="fInvert">
        <option value="0">关闭 (正向，X9D+ AUX 镜像默认)</option>
        <option value="1">开启 (反相，直连 S.Port 总线)</option>
        <option value="2">自动探测 (3秒无有效帧自动翻转)</option>
      </select>
    </div>
    <div class="row">
      <label>WiFi 热点名称 (SSID)</label>
      <input type="text" name="ssid" id="fSsid" maxlength="32" required>
    </div>
    <div class="row">
      <label>WiFi 密码 (至少 8 位，留空为无密码开放热点)</label>
      <input type="text" name="password" id="fPass" maxlength="64">
    </div>
    <div class="row">
      <label>BLE 蓝牙输出格式</label>
      <select name="bleFmt" id="fBleFmt">
        <option value="1">文本行 (text，每秒一行)</option>
        <option value="0">原始 S.Port 字节流 (raw)</option>
      </select>
    </div>
    <div class="chk">
      <input type="checkbox" id="fUdp" name="udp" value="1">
      <label for="fUdp" style="color:var(--tx)">开启 UDP 广播 (192.168.4.255:5761)</label>
    </div>
    <button type="submit" class="save">保存设置并重启</button>
    <div id="cfgMsg" class="msg"></div>
  </form>
</div>

<script>
const $=id=>document.getElementById(id);
function showTab(n){
  document.querySelectorAll('.tab').forEach((t,i)=>t.classList.toggle('active',i===n));
  document.querySelectorAll('.panel').forEach((p,i)=>p.classList.toggle('active',i===n));
  if(n===1)loadCfg();
}
function connectWs(){
  const ws=new WebSocket('ws://'+location.hostname+'/ws');
  ws.onopen=()=>{const e=$('wsSt');e.textContent='WS 已连接';e.className='badge ok'};
  ws.onclose=()=>{const e=$('wsSt');e.textContent='WS 重连中';e.className='badge bad';setTimeout(connectWs,1500)};
  ws.onmessage=ev=>{
    try{
      const d=JSON.parse(ev.data);
      const t=$('tmSt');
      t.textContent=d.active?'遥测接收中':'无遥测信号';
      t.className='badge '+(d.active?'ok':'warn');
      $('invSt').textContent=d.inv?'反相':'正向';
      $('sFrames').textContent=d.frames;
      $('sCrc').textContent=d.crcErr;
      $('sAge').textContent=d.frames>0?(d.ageMs+' ms'):'-';
      $('vRssi').textContent=d.rssi;
      $('vRxbt').textContent=d.rxbt.toFixed(1);
      $('vSwr').textContent=d.swr;
      $('vA1').textContent=d.a1.toFixed(1);
      $('vA2').textContent=d.a2.toFixed(1);
      $('vFuel').textContent=d.fuel;
      $('vVfas').textContent=d.vfas.toFixed(2);
      $('vCurr').textContent=d.curr.toFixed(1);
      $('vCellsTot').textContent=d.cellsTotal.toFixed(2);
      const ce=$('vCells');
      if(d.cells&&d.cells.length){
        ce.innerHTML=d.cells.map((v,i)=>`<span class="cell">C${i+1}: ${v.toFixed(2)}V</span>`).join('');
      }
      $('vAlt').textContent=d.alt.toFixed(2);
      $('vVspd').textContent=d.vspd.toFixed(2);
      $('vRpm').textContent=d.rpm;
      $('vTmp1').textContent=d.tmp1;
      $('vTmp2').textContent=d.tmp2;
      $('vGps').textContent=d.hasGps?(d.lat.toFixed(6)+', '+d.lon.toFixed(6)):'未定位';
      $('vGpsAlt').textContent=d.gpsAlt.toFixed(1);
      $('vGspd').textContent=(d.gspd*1.852).toFixed(1);
      $('vHdg').textContent=d.hdg.toFixed(1);
    }catch(e){}
  };
}
async function loadCfg(){
  try{
    const r=await fetch('/api/settings');
    const c=await r.json();
    $('fMode').value=c.mode;
    $('fBaud').value=c.baud;
    $('fInvert').value=c.invert;
    $('fSsid').value=c.ssid;
    $('fPass').value=c.password;
    $('fBleFmt').value=c.bleFmt;
    $('fUdp').checked=!!c.udp;
  }catch(e){}
}
async function saveCfg(ev){
  ev.preventDefault();
  const pass=$('fPass').value;
  if(pass.length>0&&pass.length<8){
    $('cfgMsg').style.color='var(--bad)';
    $('cfgMsg').textContent='WiFi 密码长度至少 8 位（或留空）';
    return false;
  }
  const p=new URLSearchParams();
  p.set('mode',$('fMode').value);
  p.set('baud',$('fBaud').value);
  p.set('invert',$('fInvert').value);
  p.set('ssid',$('fSsid').value);
  p.set('password',pass);
  p.set('bleFmt',$('fBleFmt').value);
  p.set('udp',$('fUdp').checked?'1':'0');
  try{
    const r=await fetch('/api/settings',{method:'POST',body:p});
    if(r.ok){
      $('cfgMsg').style.color='var(--ok)';
      $('cfgMsg').textContent='设置已保存，设备即将重启...';
    }else{
      $('cfgMsg').style.color='var(--bad)';
      $('cfgMsg').textContent='保存失败，请检查输入参数';
    }
  }catch(e){
    $('cfgMsg').style.color='var(--bad)';
    $('cfgMsg').textContent='请求失败';
  }
  return false;
}
connectWs();
</script>
</body>
</html>
)rawliteral";
