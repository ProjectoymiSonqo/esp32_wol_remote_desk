# ESP32-C3 Wake-on-LAN Remote

用 iPhone 喚醒家中的工作站。ESP32-C3 透過 Adafruit IO 收到指令，在區域網路廣播 Magic Packet，並定期探測電腦是否回應。手機不需連上家中 Wi-Fi。

**Firmware 2.6.0 · Scriptable Widget 3.0 · Diagnostics 2.6.0**

```text
iPhone / Scriptable  <-- HTTPS -->  Adafruit IO  <-- MQTT/TLS -->  ESP32-C3
                                                                     |
                                                         UDP 9 / ICMP Echo
                                                                     |
                                                               Workstation
```

## 安裝

1. 桌機接有線網路，啟用 Wake-on-LAN，保留固定 DHCP 位址。確認從同一區網可 Ping 桌機。若需調整防火牆，僅允許可信任區網來源的 ICMP Echo。
2. 在 Adafruit IO 的 Default 群組建立下表五個私人 Feed。
3. Arduino IDE 安裝 Espressif ESP32 開發板套件、Adafruit IO Arduino 及其相依套件。選 ESP32C3 Dev Module，開啟 firmware/ESP32_WOL_V2_6 裡的同名 .ino。
4. 在該資料夾複製 secrets.example.h 為 secrets.h。填入自己的帳號、金鑰、Wi-Fi、桌機 IPv4、有線網卡 MAC 和區網廣播位址。範例位址只供示範。config.h 的 minRSSI 預設為 -65，僅選擇高於門檻的同名最強 AP。若全部太弱，裝置會等待重試。
5. 驗證後上傳，序列埠 115200。iPhone 在 Scriptable 新增 Workstation，貼入 scriptable/Workstation.js 並執行。首次輸入帳號和金鑰，存放在 Keychain。將中型 Scriptable 小工具指向此腳本。Diagnostics.js 為可選的獨立診斷工具，共用設定。

## Feed 協議

| Key | 內容 |
| --- | --- |
| desktop-cmd | 手機送出 ping、wake、diag 或 diag: 加八位十六進位查詢碼 |
| desktop-ack | pong、wol_sent 或 wol_failed |
| desktop-status | unknown、online 或 unreachable |
| esp32-status | 每分鐘回報 r 訊號、u 運行秒數、h 可用與 m 最低可用記憶體 |
| esp32-diagnostic | 按需回傳版本、識別碼、AP、頻道、重連計數、重啟原因與 WOL 統計 |

## 驗收與限制

- Ping 應收到新的 pong。桌機睡眠時，每 15 秒探測，連續三次逾時才標記 unreachable。防火牆也可能造成無回應。
- Wake 排程發送三包，間隔 500 ms。wol_sent 只表示至少一包送出。用桌機實際狀態和 online 確認喚醒。
- Info 顯示本次查詢的診斷。重啟路由器後檢查心跳恢復、運行秒數延續、再次 Ping 及 Wake。計數器在 ESP32 重啟後歸零。
- Widget 更新由 iOS 排程。點按會開啟 Scriptable。更新時心跳超過三分鐘即顯示過期。Ping 和 Wake 共用回覆 Feed，請避免多人同時操作。
- 此分享版將個人設定抽離。未附編譯產物、原始截圖、裝置紀錄或開發歷史。


