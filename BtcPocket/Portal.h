#pragma once
static constexpr char portalHtml[]=R"POCKET(<!doctype html>
<html lang="zh-CN">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="referrer" content="no-referrer">
<title>Gate BTCUSDT 永续 · 口袋机配网</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#101316;color:#f3f4f6;font:16px/1.6 system-ui,"Microsoft YaHei",sans-serif}
main{max-width:510px;margin:auto;padding:30px 22px 35px}header{display:flex;gap:10px;align-items:center;font-weight:700;font-size:18px}
i{display:grid;place-items:center;border-radius:50%;background:#ffad39;color:#121416;width:32px;height:32px;font-style:normal;font-size:22px}
strong{font-weight:600;color:#ffb64d}h1{font-size:26px;margin:26px 0 6px}p{margin:0 0 15px;color:#b9c2cc;font-size:14px}
label{display:block;font-size:15px;margin:13px 0 5px}input,button{font:inherit;display:block;border-radius:11px;width:100%;border:1px solid #3c474e;padding:10px 13px;color:inherit;background:#1e252a}
button{background:#ffad39;color:#171514;cursor:pointer;border:0;font-weight:650;min-height:46px}button:disabled{opacity:.6}
fieldset{border:none;padding:0;margin:0;min-width:0}summary{cursor:pointer;padding:10px 0;color:#ffba59}details{margin:11px 0 13px}
.both{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}.both input{min-width:0}
#result{margin:16px 0;display:block;color:#81f0c4;font-weight:500;overflow-wrap:anywhere}#result.warn{color:#ffae93}
small{color:#9ba9b6;font-size:13px} [hidden]{display:none!important}
</style>
<main>
<header><i>₿</i> BTCUSDT <strong>永续</strong> <span style="font-size:14px;color:#9bcbff;background:#192e43;border-radius:8px;padding:2px 9px">Gate</span></header>
<h1>连接 Wi-Fi 或手机热点</h1>
<p id="intro">选择 2.4 GHz 网络。使用 iPhone 时，打开「允许其他人加入」和「最大兼容性」，保持个人热点页面打开。</p>
<p id="usb" hidden>先在口袋机上解锁。首次使用时，在设备屏幕上设置并确认四位锁屏密码。电脑端无需输入锁屏密码。</p>
<p id="serialHint" hidden>用电脑上的 Edge 或 Chrome 打开此文件，选择开发板的 USB 串口（通常是 COM3）。若端口被占用，请先关闭 Arduino 串口监视器。用手机配网时，解锁后按住 BOOT 满 8 秒打开临时热点。</p>
<button id="inspect" type="button" hidden style="color:#ffba59;background:#282e35;margin-bottom:16px">查看设备连接状态</button>
<form id="config" autocomplete="off">
<fieldset id="fields">
<label for="ssid">热点名称</label>
<input id="ssid" name="ssid" type="text" maxlength="32" autocapitalize="off" spellcheck="false" placeholder="与手机上显示的名称完全相同">
<label for="pw">热点密码</label>
<input id="pw" name="pw" type="password" maxlength="63" autocomplete="new-password" placeholder="至少 8 个字符">
<small>只改价格提醒时，两项都留空。</small>
<details id="alarm">
<summary>设置价格提醒（可选）</summary>
<p>按 Gate BTC/USDT 永续最新成交价判断。达到阈值会亮屏并播放一次短提示音，解锁后可查看提醒。也可在口袋机上解锁后短按 PWR，再点「价格提醒」设置和试听。主屏金色铃铛表示已开启提醒。仅支持整数 USDT，填 0 关闭相应提醒。留空保留原设置。</p>
<div class="both">
<div><label for="low">下限</label><input id="low" type="number" min="0" max="999999" step="1" inputmode="numeric" placeholder="不变"></div>
<div><label for="high">上限</label><input id="high" type="number" min="0" max="999999" step="1" inputmode="numeric" placeholder="不变"></div>
</div>
</details>
<button id="submit" type="submit">保存到口袋机</button>
</fieldset>
</form>
<output id="result" aria-live="polite" style="white-space:pre-line"></output>
<small>设置只发送给直连的口袋机，无需交易所账号或密钥。热点信息保存在设备本地。请勿在公共电脑上保存密码。</small>
</main>
<script>
const byId=id=>document.getElementById(id),local=location.protocol==='file:';
byId('usb').hidden=!local;
byId('serialHint').hidden=!local;
byId('inspect').hidden=!local;
function reportStatus(buffer){
 const lines=buffer.split(/\r?\n/);
 const status=lines.filter(x=>x.startsWith('BTCPOCKET/')).pop()||'';
 const routes=lines.filter(x=>x.startsWith('BTC:ROUTES ')).pop();
 const network=lines.filter(x=>x.startsWith('BTC:NETWORK ')).pop();
 if(!status||!network)throw Error('设备没有返回完整的状态，请稍后重试。');
 const names=JSON.parse(network.slice(12));
 const fields=Object.fromEntries(status.split(/\s+/).slice(1).map(x=>x.split('=')));
 const printable=s=>typeof s==='string'?s.replace(/[\x00-\x1f\x7f\u202a-\u202e\u2066-\u2069]/g,'').slice(0,32):'';
 const current=fields.wifi==='1'?printable(names.connected):'';
 const saved=printable(names.saved);
 const gate=fields.venue==='Gate';
 const summary=[gate?'Gate · BTC/USDT 永续':'当前为其他版本，请使用对应版本的配网页查看行情。','已保存的热点　'+(saved||'无'),'当前连接　'+(current||'未连接')];
 if(gate&&fields.refresh==='3')summary.push('网络正常时每 3 秒刷新最新成交价。');
 if(fields.setupHold==='8'&&fields.ap!=='1')summary.push('解锁后按住 BOOT 满 8 秒可进入配网。');
 if(fields.ap==='1')summary.push(saved?'正在配网，长按 BOOT 约 2 秒可返回行情。':'首次配网，请先保存网络。');
 else if(!current)summary.push('请确认热点已打开，并支持 2.4 GHz。');
 else if(fields.time!=='1')summary.push('等待网络校时。');
 else if(gate){
   const state=Number(fields.state),code=Number(fields.http);
   const quote=lines.filter(x=>x.startsWith('GATE BTC_USDT PERP ')).pop()?.match(/^GATE BTC_USDT PERP ([0-9.]+) USDT ts=(\d{13}) id=\d+ age=(-?\d+)$/);
   const issue={'-4':'连接中断','-6':'响应过大','-7':'连接超时','-8':'证书验证失败','-9':'域名解析失败','-10':'安全连接失败','-11':'数据异常','-12':'报价过期'};
   if(state===4&&quote&&Number(quote[3])<=30000&&Number(quote[3])>=-5000&&Date.now()-Number(quote[2])<=30000&&Date.now()-Number(quote[2])>=-5000){
     summary.push('最新成交价　'+quote[1]+' USDT');
     summary.push('成交时间　'+new Date(Number(quote[2])).toLocaleString('zh-CN',{timeZone:'Asia/Shanghai',hour12:false})+'（北京时间）');
   }else if(state===4||state===8)summary.push('当前没有满足时效要求的报价。');
   else if(state===9||code===418||code===429)summary.push('请求受限，请等待自动重试。');
   else if(state===7)summary.push('返回的报价没有通过校验。');
   else if(state===6)summary.push('Gate 行情　'+(issue[code]||(code>0?'HTTP '+code:'暂不可用')));
   else summary.push('正在连接 Gate。');
   if(routes){
     const channels=Object.fromEntries(routes.split(/\s+/).slice(1).map(x=>x.split('=')));
     summary.push('各接口最近一次请求结果');
     for(const [id,caption] of [['trades','最新成交'],['candles','合约走势 '+(fields.interval||'')],['ticker','行情摘要'],['contract','结算时间']]){
       const nr=Number(channels[id]);
       summary.push(caption+'　'+(nr===200?'成功':!nr?'未请求':issue[nr]||(nr>0?'HTTP '+nr:'请求失败')));
     }
   }
   if(fields.idle==='1')summary.push('设备已熄屏。轻点屏幕唤醒后，请在设备上解锁。');
 }
 return summary.join('\n');
}
byId('inspect').addEventListener('click',async()=>{
 byId('inspect').disabled=byId('fields').disabled=true;
 result('正在读取口袋机的状态，不会改动设置…');
 try{result(await sendUSB(null))}
 catch(err){result(err.name==='NotFoundError'?'未选择设备。':err.message||'未能读取状态。',true)}
 finally{byId('inspect').disabled=byId('fields').disabled=false}
});
const result=(s,err=false)=>{byId('result').textContent=s;byId('result').className=err?'warn':''};
const encoder=new TextEncoder();
async function sendUSB(data){
  if(!navigator.serial)throw Error('此浏览器不支持 USB 串口，请用电脑上的 Chrome 或 Edge 打开，或使用屏幕上的临时热点。');
  const port=await navigator.serial.requestPort({filters:[{usbVendorId:0x303a,usbProductId:0x1001}]});
  let reader,writer,timer;
  try{
    await port.open({baudRate:115200});
    await port.setSignals({dataTerminalReady:true,requestToSend:false});
    reader=port.readable.getReader();writer=port.writable.getWriter();
    const decoder=new TextDecoder();let buffer='';
    const wait=async expected=>{
      timer=setTimeout(()=>reader.cancel().catch(()=>{}),8500);
      try{
        while(true){
          let {value,done}=await reader.read();if(done)throw Error('设备未确认，请检查 USB、关闭其他串口程序后重试。');
          buffer=(buffer+decoder.decode(value,{stream:true})).slice(-1600);
          const status=buffer.match(/^BTCPOCKET\/[^\r\n]+\r?\n/gm)?.pop()||'';
          if(/\slocked=1\s/.test(status)||/^BTC:LOCKED\r?\n/m.test(buffer)){
            throw Error(/\bpinSet=0\b/.test(status)
              ?'请先在口袋机屏幕上设置四位锁屏密码，重复输入确认后再试。'
              :'口袋机已锁定。请在设备屏幕上解锁后重试。');
          }
          if(buffer.includes('BTC:INVALID'))throw Error('请检查名称、密码和提醒上下限。首次设置必须填写网络。');
          if(buffer.includes('BTC:SAVE_ERROR'))throw Error('设备无法保存设置，请重新连接。');
          if(typeof expected==='function'?expected(buffer):buffer.includes(expected)){const copy=buffer;buffer='';return copy;}
        }
      }finally{clearTimeout(timer)}
    };
    await new Promise(resolve=>setTimeout(resolve,420));
    await writer.write(encoder.encode('\nBTC:ID\n'));
    await wait(s=>/^BTCPOCKET\/1[^\r\n]*\r?\n/m.test(s));
    if(data===null){
      await writer.write(encoder.encode('BTC:STATUS\nBTC:NETWORK\n'));
      const buffer=await wait(s=>/^BTC:NETWORK \{[^\r\n]*\}\r?\n/m.test(s)&&s.includes('BTCPOCKET/'));
      return reportStatus(buffer);
    }
    await writer.write(encoder.encode('BTC:SET '+JSON.stringify(data)+'\n'));
    await wait('BTC:SAVED');
  }finally{
    clearTimeout(timer);
    if(reader){try{await reader.cancel()}catch{}reader.releaseLock()}
    if(writer)writer.releaseLock();
    try{await port.close()}catch{}
  }
}
byId('config').addEventListener('submit',async e=>{
 e.preventDefault();
 const ssid=byId('ssid').value,pass=byId('pw').value;
 const size=s=>encoder.encode(s).length;
 if(size(ssid)>32||(!ssid&&pass)||(ssid&&(size(pass)<8||size(pass)>63)))return result('热点名称限 32 字节，密码为 8 至 63 字节。',true);
 const data={ssid,pass};
 for(let k of ['low','high'])if(byId(k).value!=='')data[k]=Number(byId(k).value);
 if(!ssid&&data.low===undefined&&data.high===undefined)return result('请填写热点名称和密码，或展开价格提醒设置。',true);
 if(data.low&&data.high&&data.low>=data.high)return result('下限需要低于上限。',true);
 byId('fields').disabled=true;if(local)byId('inspect').disabled=true;result(local?'请选择口袋机的 USB 串口…':'正在发送设置…');
 try{
   if(local)await sendUSB(data);
   else{
     if(location.hostname!=='192.168.4.1')throw Error('请连接设备热点后，打开 192.168.4.1。');
     const r=await fetch('/save',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data),cache:'no-store'});
     if(!r.ok)throw Error('设备没有接受设置，请检查热点名称、密码和提醒上下限。');
     await r.text();
   }
   byId('config').reset();
   result('已保存。口袋机重启后，请在设备上解锁并查看 Gate 成交价。');
 }catch(err){result(err.name==='NotFoundError'?'没有选择串口，可重新提交。':err.message||'连接失败，请看口袋机上的提示。',true)}
 finally{byId('fields').disabled=false;if(local)byId('inspect').disabled=false}
});
</script>
</html>
)POCKET";
