// WOL Diagnostics 2.6.0 — Scriptable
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
    if(code===404)throw Error("請確認 desktop-cmd 與 esp32-diagnostic 已建立")
    if(code<200||code>=300)throw Error("Adafruit IO HTTP "+code)
    return JSON.parse(raw)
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
try{await main()}catch(e){await show("診斷未完成",e.message)}
Script.complete()
