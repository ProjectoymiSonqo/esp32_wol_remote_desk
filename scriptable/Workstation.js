// Workstation 3.0 — Scriptable
const base="https://io.adafruit.com/api/v2/YOUR_IO_USERNAME/feeds/"
const name="WOL_REMOTE_KEY"
async function show(title,message){
  const a=new Alert()
  a.title=title
  a.message=message
  a.addAction("完成")
  await a.presentAlert()
}
function duration(s){
  return Math.floor(s/86400)+"天 "+Math.floor(s/3600)%24+"時 "+Math.floor(s/60)%60+"分 "+s%60+"秒"
}
function render(value,id){
  const d={}
  for(const item of value.split("|")){
    const [k,v]=item.split("=")
    d[k]=v
  }
  if(d.id!==id) return null
  if(!d.v || !d.ap || !["u","r","ch","w","q","h","m","b","n","a"].every(k=>/^-?\d+$/.test(d[k]))) throw Error("診斷資料不完整")
  const resets=["未知","上電","外部重置","軟體重啟","程式異常","中斷看門狗","任務看門狗","看門狗","深度睡眠喚醒","電壓過低","SDIO"]
  return ["V"+d.v+"  ·  "+duration(+d.u),
    "啟動原因  "+(resets[d.b]||"代碼 "+d.b),"",
    d.r+" dBm  ·  CH "+d.ch,d.ap,
    "重連  Wi-Fi "+d.w+" 次 / MQTT "+d.q+" 次","",
    "可用記憶體  "+(d.h/1024).toFixed(1)+" KiB",
    "最低可用  "+(d.m/1024).toFixed(1)+" KiB","",
    "WOL 已送出 "+d.n+" 次",
    +d.a<0?"本次開機尚未送出":"上次送出於 "+duration(+d.a)+"前"].join("\n")
}
async function main(){
  let user=Keychain.contains("WOL_REMOTE_USER")?Keychain.get("WOL_REMOTE_USER"):""
  if(!user){
    if(config.runsInWidget)throw Error("請先在 Scriptable 執行")
    const prompt=new Alert()
    prompt.title="Adafruit IO Username"
    prompt.addTextField("Username")
    prompt.addAction("繼續")
    prompt.addCancelAction("取消")
    if(await prompt.presentAlert()<0)return
    user=prompt.textFieldValue(0).trim()
    if(!/^[a-zA-Z0-9_-]+$/.test(user))throw Error("請檢查帳號")
  }
  let key=Keychain.contains(name)?Keychain.get(name):""
  if(!key && config.runsInWidget)throw Error("請先在 Scriptable 執行一次")
  if(!key){
    let a=new Alert()
    a.title="Adafruit IO Key"
    a.addSecureTextField("API Key")
    a.addAction("驗證並儲存")
    a.addCancelAction("取消")
    if(await a.presentAlert()<0)return
    key=a.textFieldValue(0).trim()
    if(!key)return
  }
  async function api(path,body){
    const r=new Request(base.replace("YOUR_IO_USERNAME",encodeURIComponent(user))+path)
    r.timeoutInterval=6
    r.headers={"X-AIO-Key":key,"Content-Type":"application/json","Cache-Control":"no-cache"}
    if(body){r.method="POST";r.body=JSON.stringify(body)}
    const raw=await r.loadString()
    const code=r.response.statusCode
    if(code===404)throw Error("找不到 Feed，請檢查 "+path.split("/")[0]+"")
    if(code<200||code>=300)throw Error("Adafruit IO HTTP "+code)
    return JSON.parse(raw)
  }
  const action=config.runsInWidget?"":args.queryParameters.action
  if(action==="wake" || action==="ping"){
    const path="desktop-ack/data?limit=5"
    const previous=await api(path)
    const command=await api("desktop-cmd/data",{value:action})
    for(let i=0;i<8;i++){
      await new Promise(resolve=>Timer.schedule(1250,false,()=>resolve()))
      const ack=(await api(path)).find(row=>matches(row,previous,command,action))
      if(ack)return show("Workstation",{
        pong:"ESP32 已回覆 pong",
        wol_sent:"ESP32 已送出喚醒封包。點主畫面小工具的標題可重新查詢電腦狀態。",
        wol_failed:"ESP32 未能送出喚醒封包。"
      }[ack.value])
    }
    throw Error("指令已送至 Adafruit IO，尚未收到新回覆。")
  }
  if(action!=="info"){
    const [esp,pc]=await Promise.all(["esp32-status","desktop-status"].map(k=>api(k+"/data/last")))
    Keychain.set("WOL_REMOTE_USER",user)
    Keychain.set(name,key)
    return display(panel(snapshot(esp,pc)))
  }
  const id=Math.floor(Math.random()*4294967296).toString(16).padStart(8,"0")
  await api("desktop-cmd/data",{value:"diag:"+id})
  Keychain.set("WOL_REMOTE_USER",user)
    Keychain.set(name,key)
  for(let i=0;i<8;i++){
    await new Promise(resolve=>Timer.schedule(1500,false,()=>resolve()))
    const rows=await api("esp32-diagnostic/data?limit=5")
    for(const row of rows){
      const msg=render(String(row.value),id)
      if(msg)return show("WOL  ·  ESP32-C3",msg)
    }
  }
  throw Error("沒收到這次的回覆。請確認 ESP32 心跳及診斷 Feed。")
}
function matches(row,old,cmd,action){
  return row.id && !old.some(x=>x.id===row.id) &&
    Date.parse(row.created_at)>=Date.parse(cmd.created_at) &&
    (action==="ping"?row.value==="pong":["wol_sent","wol_failed"].includes(row.value))
}
function snapshot(esp,pc){
  const now=Date.now()
  function fresh(x){
    const age=now-Date.parse(x.created_at)
    return age>=-30000 && age<=180000
  }
  const fields={}
  for(const part of String(esp.value).split("|")){
    const [k,v]=part.split("=")
    fields[k]=Number(v)
  }
  const good=fresh(esp)&&Number.isFinite(fields.r)&&fields.u>=0
  const pcState=good&&fresh(pc)?pc.value:"unknown"
  const u=fields.u
  const time=u>=86400?Math.floor(u/86400)+"d "+Math.floor(u/3600)%24+"h":
    u>=3600?Math.floor(u/3600)+"h "+Math.floor(u/60)%60+"m":Math.floor(u/60)+"m "+u%60+"s"
  return {good,pcState,r:good?fields.r+" dBm":"—",time:good?time:"—"}
}
const mint="58E7C1",white="F4F8FF",muted="ADC1D6",amber="FFC381"
function url(a){return "scriptable:///run?scriptName="+encodeURIComponent(Script.name())+"&action="+a}
function row(parent){
  const s=parent.addStack()
  s.layoutHorizontally()
  s.centerAlignContent()
  return s
}
function label(p,value,size,color,bold=false){
  const t=p.addText(value)
  t.font=bold?Font.semiboldSystemFont(size):Font.mediumSystemFont(size)
  t.textColor=new Color(color)
  t.lineLimit=1
  t.minimumScaleFactor=0.74
}
function icon(p,name,size,color){
  const symbol=SFSymbol.named(name)
  if(!symbol)return
  const img=p.addImage(symbol.image)
  img.tintColor=new Color(color)
  img.imageSize=new Size(size,size)
  p.addSpacer(5)
}
function panel(d,error){
  const w=new ListWidget()
  w.setPadding(13,15,13,15)
  const g=new LinearGradient()
  g.colors=["18384A","122237","0B1121"].map(x=>new Color(x))
  g.locations=[0,0.55,1]
  g.startPoint=new Point(0,0)
  g.endPoint=new Point(1,1)
  w.backgroundGradient=g
  w.refreshAfterDate=new Date(Date.now()+300000)
  w.url=url("refresh")
  const top=row(w)
  icon(top,"desktopcomputer",18,mint)
  label(top,"Workstation",15,white,true)
  top.addSpacer()
  const df=new DateFormatter()
  df.dateFormat="HH:mm"
  label(top,df.string(new Date()),12,muted)
  w.addSpacer()
  if(error){
    label(w,error,13,amber)
  }else{
    const middle=row(w)
    const on=d.pcState==="online",down=d.pcState==="unreachable"
    label(middle,on?"電腦在線":down?"電腦無回應":"狀態未知",21,on?white:amber,true)
    middle.addSpacer()
    const badge=row(middle)
    const tint=d.good?mint:amber
    badge.setPadding(4,8,4,8)
    badge.cornerRadius=11
    badge.backgroundColor=new Color(tint,0.13)
    label(badge,d.good?"●  ESP32 在線":"●  心跳過期",11,tint,true)
    w.addSpacer(5)
    const stats=row(w)
    icon(stats,"wifi",13,muted)
    label(stats,d.r,12,muted)
    stats.addSpacer()
    icon(stats,"clock",12,muted)
    label(stats,"ESP  "+d.time,12,muted)
  }
  w.addSpacer()
  const actions=row(w)
  for(const [key,title,sym] of [["wake","Wake","power"],["ping","Ping","waveform.path.ecg"],["info","Info","info.circle"]]){
    if(key!=="wake")actions.addSpacer(7)
    const b=row(actions)
    b.url=url(key)
    b.cornerRadius=11
    b.setPadding(9,6,9,6)
    const primary=key==="wake"
    b.backgroundColor=primary?new Color(mint):new Color("FFFFFF",0.105)
    const c=primary?"092A30":white
    b.addSpacer()
    icon(b,sym,14,c)
    label(b,title,13,c,true)
    b.addSpacer()
  }
  return w
}
async function display(w){
  if(config.runsInWidget)Script.setWidget(w)
  else await w.presentMedium()
}
try{await main()}catch(e){
  if(config.runsInWidget)Script.setWidget(panel(null,"無法更新 · 點此重試"))
  else await show("Workstation",e.message)
}
Script.complete()

