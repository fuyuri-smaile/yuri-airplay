Yuri AirPlay for Windows
============================

Shows AirPlay screen mirroring from an iPhone, iPad or Mac in a window on
this PC, with sound. No OBS needed.

Requirements
  - Windows 10 / 11, 64-bit
  - Apple Bonjour ("Bonjour Print Services for Windows"):
    https://support.apple.com/kb/DL999
  - The Apple device and this PC on the same network

Install
  Run YuriAirPlay-Setup-<version>.exe. Setup adds Start menu (and
  optionally desktop) shortcuts, allows the program through Windows
  Firewall, and offers to open the Bonjour download page if it is missing.
  Uninstall from Windows Settings -> Apps.

How to use
  1. Open Yuri AirPlay. The home page lets you pick the device type
     (iPhone: tall window, iPad: 4:3, Mac: widescreen), how many devices,
     resolution, frame rate and language. Click "Start receiving" (Enter).
  2. On the iPhone / iPad / Mac: Control Center -> Screen Mirroring ->
     choose "Yuri AirPlay" (or the name you set).
  3. Closing the window stops receiving and returns to the home page;
     closing the home page exits. Right-click -> Back to home page works too.

If the device lists the receiver but cannot connect
  Windows Firewall is probably blocking the program (setup normally allows
  it). Right-click Allow-Firewall.bat -> "Run as administrator".
  Also make sure your Wi-Fi is a "Private" network in Windows settings.

Two devices at once
  Right-click -> Devices at once -> 2 devices (separate windows). A second
  window opens and Apple devices see two receivers ("Yuri AirPlay" and
  "Yuri AirPlay 2" by default; rename both via Rename receiver...).
  Pick a different one on each device. Each window has its own full screen
  (F11) and mute (M), and remembers where it was placed. Closing the second
  window switches back to one device; closing the first one returns to
  the home page.

Controls
  F11 / double-click / Alt+Enter   full screen (Esc to leave)
  M                                mute
  Right-click                      menu: rename, devices at once,
                                   resolution, frame rate, language,
                                   always on top, restart server, back to
                                   home page, log file

Settings and the log file are stored in %APPDATA%\Yuri AirPlay.
Keep all the DLL files in the same folder as YuriAirPlay.exe.

Network ports: TCP 7000, 7100 and UDP 6000, 6001, 7011 (+ mDNS UDP 5353);
the second receiver uses TCP 7002, 7102 and UDP 6002, 6003, 7013.
Only one AirPlay receiver can use these ports at a time, so close OBS's
AirPlay source while this program is running.

----------------------------------------------------------------------------
วิธีใช้ (ภาษาไทย)
  1. ติดตั้ง Apple Bonjour ก่อน (ลิงก์ด้านบน)
  2. เปิด YuriAirPlay.exe ถ้า Windows Firewall ถาม ให้กด "อนุญาต"
  3. บน iPhone / iPad / Mac: ศูนย์ควบคุม -> การสะท้อนหน้าจอ (Screen
     Mirroring) -> เลือก "Yuri AirPlay"
  ถ้า iPhone เห็นชื่อเครื่องแต่เชื่อมต่อไม่ได้: คลิกขวาที่ Allow-Firewall.bat
  -> "Run as administrator" และตั้ง Wi-Fi เป็นเครือข่ายแบบ "Private"
  คลิกขวาที่หน้าต่างเพื่อเปลี่ยนชื่อ ความละเอียด เฟรมเรต ฯลฯ
  เชื่อมต่อ 2 เครื่องพร้อมกัน: คลิกขวา -> จำนวนอุปกรณ์ที่เชื่อมต่อพร้อมกัน
  -> 2 เครื่อง (แยกหน้าต่าง) จะมีหน้าต่างที่ 2 เปิดขึ้นมา
  ให้แต่ละเครื่องเลือกชื่อเครื่องรับคนละตัว ปิดหน้าต่างที่ 2 = กลับเป็น 1 เครื่อง
  กด F11 หรือดับเบิลคลิกเพื่อเต็มจอ, กด M เพื่อปิด/เปิดเสียง
