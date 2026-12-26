#include "ui-strings.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#endif

static const struct ui_strings english = {
	.font = L"Segoe UI",

	.status_starting = L"Starting…",
	.status_ready = L"Ready for AirPlay",
	.status_connecting = L"Connecting…",
	.status_error = L"Can't start",
	.ready_body_fmt =
		L"On your iPhone, iPad or Mac, open Control Center → Screen Mirroring\n"
		L"and choose “%ls”.",
	.ready_note = L"Your device and this PC must be on the same Wi-Fi / network.",
	.hint = L"Right-click for options  ·  F11 or double-click for full screen",
	.err_bonjour_title = L"Apple Bonjour is not installed",
	.err_bonjour_body =
		L"Bonjour lets iPhone, iPad and Mac find this PC.\n"
		L"Install “Bonjour Print Services for Windows” (right-click → Download Bonjour),\n"
		L"then right-click → Restart server.",
	.err_bonjour_stopped_title = L"The Bonjour Service is not running",
	.err_bonjour_stopped_body =
		L"Bonjour is installed but its Windows service has stopped, so Apple devices can't find this PC.\n"
		L"Press Win+R, type services.msc, find “Bonjour Service” and click Start.\n"
		L"This window reconnects by itself as soon as the service is back.",
	.err_start_title = L"Could not start the AirPlay receiver",
	.err_start_body =
		L"Another AirPlay receiver (for example OBS with the AirPlay plugin) may be using the network ports.\n"
		L"Close it, then right-click → Restart server.",

	.m_fullscreen = L"Full screen\tF11",
	.m_topmost = L"Always on top",
	.m_mute = L"Mute\tM",
	.m_rename = L"Rename receiver…",
	.m_resolution = L"Resolution",
	.m_res_native = L"Device native (recommended)",
	.m_fps = L"Frame rate",
	.m_devices = L"Devices at once",
	.m_devices_1 = L"1 device",
	.m_devices_2 = L"2 devices (separate windows)",
	.m_restart = L"Restart server",
	.m_language = L"Language / ภาษา",
	.m_lang_auto = L"Automatic (Windows language)",
	.m_open_log = L"Open log file",
	.m_get_bonjour = L"Download Bonjour…",
	.m_exit = L"Exit",

	.rename_title = L"Rename receiver",
	.rename_prompt = L"Name shown under Screen Mirroring on iPhone, iPad and Mac:",
	.rename_prompt2 = L"Name of the second receiver (used in 2-device mode):",
	.name_too_long = L"That name is too long. Please use a shorter name.",
	.names_must_differ = L"The two receivers need different names.",
	.ok = L"OK",
	.cancel = L"Cancel",

	.home_subtitle = L"Mirror the screen of your iPhone, iPad or Mac onto this PC.",
	.home_name_label = L"SHOWN ON YOUR DEVICE AS",
	.home_rename = L"Rename",
	.home_device_title = L"What are you connecting?",
	.home_settings_title = L"Settings",
	.dev_iphone_desc = L"Tall portrait window",
	.dev_ipad_desc = L"4:3 landscape window",
	.dev_mac_desc = L"Widescreen window",
	.home_devices = L"Devices at once",
	.home_one = L"1 device",
	.home_two = L"2 devices",
	.home_auto = L"Auto",
	.home_topmost = L"Always on top",
	.home_show_home = L"Show this page at startup",
	.home_discord = L"Show status on Discord",
	.up_idle = L"v%ls  ·  Check for updates",
	.up_checking = L"Checking for updates…",
	.up_latest = L"v%ls  ·  Up to date",
	.up_available = L"Update to v%ls",
	.up_downloading = L"Downloading update  %d%%",
	.up_ready = L"Install v%ls and restart",
	.up_installing = L"Installing update…",
	.up_check_failed = L"Couldn't check  ·  Try again",
	.up_failed = L"Update failed  ·  Try again",
	.dc_home = L"Getting ready",
	.dc_waiting = L"Waiting for %ls",
	.dc_waiting_state = L"Ready to receive",
	.dc_mirroring = L"Mirroring %ls",
	.dc_mirroring_two = L"Mirroring 2 devices",
	.dc_button = L"Get Yuri AirPlay",
	.home_start = L"Start receiving",
	.home_start_hint = L"Enter",
	.m_home = L"Back to home page",

	.muted_suffix = L" (muted)",
	.already_running = L"Yuri AirPlay is already running.",
	.startup_failed = L"Yuri AirPlay could not start:\n",
};

static const struct ui_strings thai = {
	.font = L"Leelawadee UI",

	.status_starting = L"กำลังเริ่มต้น…",
	.status_ready = L"พร้อมรับภาพ AirPlay",
	.status_connecting = L"กำลังเชื่อมต่อ…",
	.status_error = L"เริ่มทำงานไม่ได้",
	.ready_body_fmt =
		L"บน iPhone, iPad หรือ Mac เปิดศูนย์ควบคุม → การสะท้อนหน้าจอ (Screen Mirroring)\n"
		L"แล้วเลือก “%ls”",
	.ready_note = L"อุปกรณ์และคอมพิวเตอร์เครื่องนี้ต้องต่อ Wi-Fi หรือเครือข่ายเดียวกัน",
	.hint = L"คลิกขวาเพื่อตั้งค่า  ·  กด F11 หรือดับเบิลคลิกเพื่อเต็มจอ",
	.err_bonjour_title = L"ยังไม่ได้ติดตั้ง Apple Bonjour",
	.err_bonjour_body =
		L"Bonjour ช่วยให้ iPhone, iPad และ Mac มองเห็นคอมพิวเตอร์เครื่องนี้\n"
		L"ติดตั้ง “Bonjour Print Services for Windows” (คลิกขวา → ดาวน์โหลด Bonjour)\n"
		L"จากนั้นคลิกขวา → เริ่มเซิร์ฟเวอร์ใหม่",
	.err_bonjour_stopped_title = L"บริการ Bonjour หยุดทำงานอยู่",
	.err_bonjour_stopped_body =
		L"ติดตั้ง Bonjour ไว้แล้ว แต่บริการของ Windows หยุดอยู่ iPhone, iPad และ Mac เลยมองไม่เห็นเครื่องนี้\n"
		L"กด Win+R พิมพ์ services.msc หา “Bonjour Service” แล้วกด Start\n"
		L"หน้าต่างนี้จะเชื่อมต่อใหม่เองทันทีที่บริการกลับมาทำงาน",
	.err_start_title = L"เปิดตัวรับ AirPlay ไม่สำเร็จ",
	.err_start_body =
		L"อาจมีโปรแกรมรับ AirPlay ตัวอื่นใช้พอร์ตเครือข่ายอยู่ (เช่น OBS ที่ติดตั้งปลั๊กอิน AirPlay)\n"
		L"ปิดโปรแกรมนั้นก่อน แล้วคลิกขวา → เริ่มเซิร์ฟเวอร์ใหม่",

	.m_fullscreen = L"เต็มจอ\tF11",
	.m_topmost = L"แสดงอยู่บนสุดเสมอ",
	.m_mute = L"ปิดเสียง\tM",
	.m_rename = L"เปลี่ยนชื่อเครื่องรับ…",
	.m_resolution = L"ความละเอียด",
	.m_res_native = L"ตามอุปกรณ์ (แนะนำ)",
	.m_fps = L"เฟรมเรต",
	.m_devices = L"จำนวนอุปกรณ์ที่เชื่อมต่อพร้อมกัน",
	.m_devices_1 = L"1 เครื่อง",
	.m_devices_2 = L"2 เครื่อง (แยกหน้าต่าง)",
	.m_restart = L"เริ่มเซิร์ฟเวอร์ใหม่",
	.m_language = L"ภาษา / Language",
	.m_lang_auto = L"อัตโนมัติ (ตามภาษาของ Windows)",
	.m_open_log = L"เปิดไฟล์ log",
	.m_get_bonjour = L"ดาวน์โหลด Bonjour…",
	.m_exit = L"ออก",

	.rename_title = L"เปลี่ยนชื่อเครื่องรับ",
	.rename_prompt = L"ชื่อที่จะแสดงในเมนู Screen Mirroring ของ iPhone, iPad และ Mac:",
	.rename_prompt2 = L"ชื่อเครื่องรับตัวที่ 2 (ใช้ในโหมด 2 เครื่อง):",
	.name_too_long = L"ชื่อยาวเกินไป กรุณาใช้ชื่อที่สั้นลง",
	.names_must_differ = L"ชื่อเครื่องรับทั้งสองต้องไม่ซ้ำกัน",
	.ok = L"ตกลง",
	.cancel = L"ยกเลิก",

	.home_subtitle = L"แสดงหน้าจอ iPhone, iPad หรือ Mac บนคอมพิวเตอร์เครื่องนี้",
	.home_name_label = L"ชื่อที่จะเห็นบนอุปกรณ์",
	.home_rename = L"เปลี่ยนชื่อ",
	.home_device_title = L"จะเชื่อมต่อกับอุปกรณ์อะไร",
	.home_settings_title = L"ตั้งค่า",
	.dev_iphone_desc = L"หน้าต่างแนวตั้ง",
	.dev_ipad_desc = L"หน้าต่างแนวนอน 4:3",
	.dev_mac_desc = L"หน้าต่างจอกว้าง",
	.home_devices = L"จำนวนอุปกรณ์",
	.home_one = L"1 เครื่อง",
	.home_two = L"2 เครื่อง",
	.home_auto = L"อัตโนมัติ",
	.home_topmost = L"แสดงอยู่บนสุดเสมอ",
	.home_show_home = L"แสดงหน้านี้ทุกครั้งที่เปิดโปรแกรม",
	.home_discord = L"แสดงสถานะบน Discord",
	.up_idle = L"v%ls  ·  ตรวจหาอัปเดต",
	.up_checking = L"กำลังตรวจหาอัปเดต…",
	.up_latest = L"v%ls  ·  เป็นเวอร์ชันล่าสุด",
	.up_available = L"อัปเดตเป็น v%ls",
	.up_downloading = L"กำลังดาวน์โหลดอัปเดต  %d%%",
	.up_ready = L"ติดตั้ง v%ls แล้วเปิดใหม่",
	.up_installing = L"กำลังติดตั้งอัปเดต…",
	.up_check_failed = L"ตรวจไม่สำเร็จ  ·  ลองอีกครั้ง",
	.up_failed = L"อัปเดตไม่สำเร็จ  ·  ลองอีกครั้ง",
	.dc_home = L"กำลังเตรียมตัว",
	.dc_waiting = L"รอเชื่อมต่อ %ls",
	.dc_waiting_state = L"พร้อมรับภาพ",
	.dc_mirroring = L"กำลังแชร์หน้าจอ %ls",
	.dc_mirroring_two = L"กำลังแชร์หน้าจอ 2 เครื่อง",
	.dc_button = L"ดาวน์โหลด Yuri AirPlay",
	.home_start = L"เริ่มรับภาพ",
	.home_start_hint = L"Enter",
	.m_home = L"กลับหน้าหลัก",

	.muted_suffix = L" (ปิดเสียง)",
	.already_running = L"Yuri AirPlay เปิดอยู่แล้ว",
	.startup_failed = L"Yuri AirPlay เริ่มทำงานไม่ได้:\n",
};

#ifndef _WIN32
/* Linux: Bonjour is the Avahi daemon, and the "automatic" language
 * follows the locale ($LANG). */
static struct ui_strings english_linux, thai_linux;

static void make_linux_strings(void)
{
	if (english_linux.font)
		return;
	english_linux = english;
	english_linux.font = L"sans";
	english_linux.err_bonjour_title = L"Avahi (Bonjour) is not available";
	english_linux.err_bonjour_body =
		L"Avahi lets iPhone, iPad and Mac find this computer.\n"
		L"Install it: sudo apt install avahi-daemon libavahi-compat-libdnssd1\n"
		L"then start it: sudo systemctl enable --now avahi-daemon";
	english_linux.err_bonjour_stopped_title =
		L"The Avahi daemon is not running";
	english_linux.err_bonjour_stopped_body =
		L"Apple devices can't find this computer until it runs.\n"
		L"Start it: sudo systemctl enable --now avahi-daemon\n"
		L"Yuri AirPlay reconnects by itself once it is back.";
	english_linux.m_lang_auto = L"Automatic (system language)";
	english_linux.ready_note =
		L"Your device and this computer must be on the same Wi-Fi / network.";
	english_linux.home_subtitle =
		L"Mirror the screen of your iPhone, iPad or Mac onto this computer.";

	thai_linux = thai;
	thai_linux.font = L"sans";
	thai_linux.err_bonjour_title = L"ไม่พบ Avahi (Bonjour)";
	thai_linux.err_bonjour_body =
		L"Avahi ช่วยให้ iPhone, iPad และ Mac มองเห็นคอมพิวเตอร์เครื่องนี้\n"
		L"ติดตั้ง: sudo apt install avahi-daemon libavahi-compat-libdnssd1\n"
		L"แล้วเปิดใช้: sudo systemctl enable --now avahi-daemon";
	thai_linux.err_bonjour_stopped_title = L"Avahi daemon หยุดทำงานอยู่";
	thai_linux.err_bonjour_stopped_body =
		L"iPhone, iPad และ Mac จะมองไม่เห็นเครื่องนี้จนกว่าจะเปิดใช้\n"
		L"เปิดใช้: sudo systemctl enable --now avahi-daemon\n"
		L"เมื่อกลับมาทำงาน Yuri AirPlay จะเชื่อมต่อใหม่เอง";
	thai_linux.m_lang_auto = L"อัตโนมัติ (ตามภาษาของระบบ)";
}

static bool locale_is_thai(void)
{
	const char *vars[] = {"LC_ALL", "LC_MESSAGES", "LANG"};
	for (int i = 0; i < 3; i++) {
		const char *v = getenv(vars[i]);
		if (v && *v)
			return strncmp(v, "th", 2) == 0;
	}
	return false;
}
#endif

const struct ui_strings *ui_strings_get(int language)
{
#ifdef _WIN32
	switch (language) {
	case UI_LANG_ENGLISH:
		return &english;
	case UI_LANG_THAI:
		return &thai;
	default:
		return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_THAI
			       ? &thai
			       : &english;
	}
#else
	make_linux_strings();
	switch (language) {
	case UI_LANG_ENGLISH:
		return &english_linux;
	case UI_LANG_THAI:
		return &thai_linux;
	default:
		return locale_is_thai() ? &thai_linux : &english_linux;
	}
#endif
}
