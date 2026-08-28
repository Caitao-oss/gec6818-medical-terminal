# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Collaboration mode

The user writes their own code. Do **not** modify any file unless the user explicitly commands it — provide analysis, explanations and code sketches in conversation instead. When the user does ask for a change, match the existing comment style (Chinese comments, one intent per comment line).

## Project

LVGL 8.2 ported to a bare Linux framebuffer (800x480, 32bpp) on a GEC6818 embedded board (armv7l, BusyBox) with a gslX680 touch panel. `main.c` initializes fbdev display + evdev touch input, then launches the app UI. All application code lives in `my_project/`; the `lvgl/` and `lv_drivers/` trees are vendored and must not be modified (configuration goes through `lv_conf.h` and `lv_drv_conf.h` at the repo root).

Target app: the 智慧医疗终端 (smart medical terminal) described in `智慧终端一体系统需求文档.md` (on the VMware shared folder `/mnt/hgfs/YUEQIAN_QIANRUSHI/LVGL/linux/lv_port_linux-release-v8.2/`). Modules: patient CRUD, health monitoring (pthread + mutex + chart), records, medicine reminders, media, SOS, settings. Layering rule from the doc: UI callbacks must not touch SQLite directly — UI → business module → database module.

## Build

```bash
cd /home/ct/board/lv_port_linux-release-v8.2
cmake -B build            # re-run after adding/removing .c files (file(GLOB) is configure-time only)
cmake --build build -j
```

- The configured toolchain is the cross compiler `/usr/local/arm/5.4.0/usr/bin/arm-linux-gcc` (cached in `build/CMakeCache.txt`); `build/demo` is a 32-bit ARM ELF, run on the board, not on this host. A fresh `build/` does **NOT** pick the toolchain up by itself — configure explicitly: `rm -rf build && cmake -B build -DCMAKE_C_COMPILER=/usr/local/arm/5.4.0/usr/bin/arm-linux-gcc` (verify with `file build/demo` → ARM, not x86-64). If `build/` contains root-owned files (created by running the demo from the wrong cwd on the board), delete them from the board side — the PC user can't `rm` them.
- Binary is `build/demo`. The root `Makefile` is the original upstream build and does **not** compile `my_project/` — use CMake. There are no tests or linters; verification is compiling and running on the board.

## Deploy / run on the board

The board (root@192.168.47.101, password provided by the user) NFS-mounts this project directory at `/mnt/nfs`, so binaries are instantly visible — no scp needed.

```bash
# on the board:
kill -9 $(ps -A | grep './demo' | grep -v grep | awk '{print $1}')   # pkill -x demo is unreliable here
cd /mnt/nfs/lv_port_linux-release-v8.2/my_project/mydata             # MUST run from here: login reads user_passwd_save.txt by relative path
/mnt/nfs/lv_port_linux-release-v8.2/build/demo
```

Non-interactive restart from the PC (the running process does NOT pick up a rebuilt binary — always kill + relaunch):

```bash
sshpass -p <password> ssh root@192.168.47.101 "kill -9 \$(ps -A | grep './demo' | grep -v grep | awk '{print \$1}') 2>/dev/null; cd /mnt/nfs/lv_port_linux-release-v8.2/my_project/mydata; setsid nohup /mnt/nfs/lv_port_linux-release-v8.2/build/demo > /tmp/demo.log 2>&1 &"
```

(`setsid nohup` keeps it alive after the ssh session closes; never commit the password.)

Login credentials come line-by-line as `user,passwd` from `my_project/mydata/user_passwd_save.txt` (gitignored — do not commit it or any secrets; the GitHub remote is public).

## Architecture

- `main.c` — business-module init first (logger → config → database → network thread → health thread), then display/input init (`fbdev_init`, `evdev_init`), `ui_login_all()` as the entry screen, and the tickless `lv_timer_handler()` loop. While `g_video_playing` is set the loop pauses LVGL flushing (the video player writes `/dev/fb0` directly) but keeps polling `evdev_read()`: the video loops forever (`-loop 0`), so a tap anywhere kills `g_video_pid` (SIGTERM; the watch thread's waitpid then restores rendering), guarded by a 500ms grace so the tap that started the video doesn't kill it. On the playing→stopped edge the loop calls `lv_obj_invalidate(lv_scr_act())` — without it the screen keeps showing the player's last frozen frame because LVGL never repaints areas nothing invalidated. Provides `custom_tick_get()` required by `lv_conf.h` (`LV_TICK_CUSTOM`).
- `my_project/myinclude/general_include.h` — central header: includes lvgl + libc/socket headers and declares every screen/module entry point. Includes lvgl itself so `.c` files don't have to.
- `my_project/mysrc/ui/` — one file per screen, one aggregate entry function per screen (`ui_login_all()`, `ui_main_all()`, …). Pages switch by building a screen with `lv_obj_create(NULL)` and `lv_scr_load()`. All sub-pages share the `ui_page_create()` scaffold (background image + title + oversized back button) plus `ui_page_keyboard_create()`/`ui_page_textarea_setup()` (soft-keyboard plumbing), so a change there applies to every sub-page at once. UI callbacks never run SQL — they call business-layer functions.
- `my_project/mysrc/` — business/data modules per the doc's layering (UI → patient/medicine/health → database → SQLite): `database.c` (sqlite3 prepare/bind/step, all 3 tables), `patient.c`/`medicine.c` (validation + thin wrappers), `health.c` (pthread采集 thread, mutex-protected HealthData + per-metric history rings; the health page's lv_timer does the periodic SQLite insert, not the thread), `network.c` (TCP client thread: 5-retry reconnect + PING/PONG heartbeat, all send+recv pairs under one mutex; right after each successful connect it runs `time_sync()` — sends `TIME`, parses the server's `TIME|Y-m-d H:M:S` reply, `mktime` + `settimeofday` — because the board's RTC has no battery and loses time at every power-off), `config.c` (system.conf via Linux IO), `logger.c` (system.log, append fd + mutex; writes to `log/` under the **run directory** via its own `log_dir_ensure()` — with the NFS setup that's `mydata/log/system.log`, readable directly from the PC side).
- `my_project/myinclude/` — all module headers plus `ui_chinese_font.c` (generated 16px CJK font, see below).
- `my_project/sqlite/` — SQLite amalgamation (3.45.1) built as the `sqlite3_static` STATIC lib (warnings off via `-w`); needs `-ldl` on the link line.
- `server/medical_server.c` — PC-side TCP server: socket/bind/listen/accept, line protocol PATIENT|/HEALTH|/SOS/PING/TIME with OK|*/PONG/TIME| replies, handles TCP sticky packets. **The CMake-built `build/medical_server` is cross-compiled ARM and cannot run on the host** — for the PC build `gcc -o /tmp/medical_server_pc server/medical_server.c` and run `/tmp/medical_server_pc [port]` (default 8888; the board's `system.conf` currently points at the PC with port 55555). It handles **one client at a time** with a blocking `recv` loop: if the board dies abruptly (power loss, no FIN), the server blocks forever on the dead socket and refuses every new connection — **restart the server after any abnormal board disconnect**, then restart the demo if its 5 retries are exhausted. `nohup`-launched, its stdout is block-buffered, so the log looks empty — run it in a foreground terminal to see `[PATIENT]`/`[SOS]` prints live.
- `my_project/mydata/` — run directory on the board: `ui_loign_bmp.c` (generated 800x480 TRUE_COLOR array of the login background; regenerate by resizing the source image to 800x480 first — a 1280x720 source produced a background that didn't render), `user_passwd_save.txt`, and `assets/{images,video}/` for the 健康宣教 page (BMP images decoded at runtime, mp4 played via fork/exec of mplayer/ffplay/gst-launch).
- **Data directory**: `/data/medical` on the board, auto-fallback to `./data/medical` where `/data` isn't writable (PC debugging). Holds `medical.db`, `system.conf`; created by `data_dir_ensure()` in config.c. (The log no longer lives here — it moved to `mydata/log/system.log`, see the `logger.c` bullet.)
- **Viewing the board's screen remotely**: `ssh root@… "cat /dev/fb0" > snap.bin` then decode on the PC with PIL: `Image.frombytes('RGBA', (800,480), data[:800*480*4], 'raw', 'BGRA')` — raw byte order is B,G,R,A. `/dev/fb0` is 3× the frame size (multiple buffers) — take the first 800\*480\*4 bytes. This is the fastest way to debug "code looks right but the board renders wrong" layout bugs.

## Common command examples

All in one place, ready to copy-paste. `<password>` is the board's root password (ask the user, never commit it).

```bash
# ---- build + deploy + restart on the board ----
cd /home/ct/board/lv_port_linux-release-v8.2
cmake --build build -j
sshpass -p <password> ssh root@192.168.47.101 "kill -9 \$(ps -A | grep './demo' | grep -v grep | awk '{print \$1}') 2>/dev/null; sleep 1; cd /mnt/nfs/lv_port_linux-release-v8.2/my_project/mydata; setsid nohup /mnt/nfs/lv_port_linux-release-v8.2/build/demo > /tmp/demo.log 2>&1 & sleep 2; ps -A | grep demo | grep -v grep"

# ---- PC-side TCP server (build/medical_server is ARM, compile your own) ----
gcc -o /tmp/medical_server_pc server/medical_server.c
/tmp/medical_server_pc 55555          # run in a FOREGROUND terminal to see [PATIENT]/[SOS] prints
kill $(pgrep -f '^/tmp/medical_server_pc')   # restart it after ANY abnormal board disconnect

# ---- logs (board log lives on the NFS share, readable from the PC) ----
tail -f my_project/mydata/log/system.log            # live app log
cat my_project/mydata/log/system.log                # full app log
sshpass -p <password> ssh root@192.168.47.101 "cat /tmp/demo.log"   # demo stdout/stderr (crashes)

# ---- grab a screenshot of the board's screen ----
sshpass -p <password> ssh root@192.168.47.101 "cat /dev/fb0" > /tmp/fb.bin
python3 -c "from PIL import Image; d=open('/tmp/fb.bin','rb').read(); Image.frombytes('RGBA',(800,480),d[:800*480*4],'raw','BGRA').save('/tmp/fb.png')"

# ---- capture raw touch events for 30s (touch the screen during the window) ----
sshpass -p <password> ssh root@192.168.47.101 "timeout -t 30 cat /dev/input/event0 | od -A d -t x1 | head -30"

# ---- touch hardware sanity check ----
# healthy boot probe logs NO "ack was not received"; IRQ count only rises while touching
sshpass -p <password> ssh root@192.168.47.101 "dmesg | grep -i 'gsl\|ack' | tail -6; grep gslX680 /proc/interrupts; sleep 6; grep gslX680 /proc/interrupts"

# ---- set the board clock manually (auto-syncs via TCP on connect; RTC loses time at power-off) ----
sshpass -p <password> ssh root@192.168.47.101 "date -s \"$(date '+%F %T')\""

# ---- inspect the SQLite database (it is NOT on the NFS share; pull it to the PC first) ----
sshpass -p <password> ssh root@192.168.47.101 "cat /data/medical/medical.db" > /tmp/medical.db
sqlite3 /tmp/medical.db "SELECT * FROM patients;"
```

Note: the board's BusyBox `timeout` needs `-t SECS`; `pkill -x demo` is unreliable on the board (use the `ps | grep | awk | kill` pipeline); on the PC, `pkill -f <pattern>` can kill your own shell if the pattern appears in your command line — prefer `kill $(pgrep -f '^/tmp/...')` with a `^` anchor.

## Things that bite

- **Chinese text**: default Montserrat fonts have no CJK glyphs; every widget with Chinese text needs `lv_obj_set_style_text_font(obj, &ui_chinese_font, 0)`. The font covers ASCII + exactly the characters listed at generation time — new UI strings with new characters render blank. **Regenerate with `tools/gen_font.sh`** (collect new chars with `tools/gen_chars.sh`, paste into SYMBOLS, rerun). Key gotcha baked into the script: `DroidSansFallbackFull.ttf` has NO Latin glyphs (ASCII must come from `DejaVuSans.ttf` via a second `--font` arg, and ℃○● 0x2103/0x25CB/0x25CF must be in the DejaVu `--range`, everything ≥0x2103 rides on the Droid segment). Verify coverage by decoding the `unicode_list` arrays in the generated file (sparse entries are **absolute offsets from `range_start`**, not deltas). LVGL's built-in `lv_font_simsun_16_cjk` misses common chars — do not rely on it. Note "登录" not "登陆" (陆 is not in the font).
- **Font must be uncompressed**: `lv_conf.h` has `LV_USE_FONT_COMPRESSED 0`, so a font file with `.bitmap_format = 1` (RLE) renders **every glyph blank** while default-font ASCII still displays — symptom: all Chinese gone but dates/numbers fine. This happened when the font was regenerated without `--no-compress`. Always regenerate via `tools/gen_font.sh` (it passes `--no-compress`); after regenerating check `.bitmap_format = 0` in the output. If regenerating by hand elsewhere, don't trust a file whose header opts line lacks `--no-compress`.
- **Background images**: login uses `mydata/ui_loign_bmp.c`; the home page and every sub-page (via `ui_page_create()`) share `mydata/ui_main.c` (symbol `ui_main`, 800x480, only the `LV_COLOR_DEPTH == 32` section — the board runs 32bpp). Source BMPs live in the shared folder `.../lv_port_linux-release-v8.2/mydata/*.bmp` (e.g. `ui_main.bmp`); regenerate by resizing to **800x480 first** (a 1280x720 array renders nothing — bit both pages already), then emitting bytes in LVGL 32-bit order B,G,R,A. Careful when parsing existing C arrays: comment lines contain `0xFF` tokens that must not be captured as pixel data. The image is light blue-green, so page text is dark (`0x1a3a5c` titles, `0x333333`/`0x444444` labels) — new widgets should not use white text. Create the bg image immediately after the screen and all later children stack on top naturally.
- **Gitignored generated files**: `.gitignore` excludes `ui_loign_bmp.c`, `*.bmp`, `ui_chinese_font.c`, `build/` — a fresh clone won't build until these are regenerated. Don't remove those ignore rules (public repo).
- **Touch calibration**: the gslX680 reports perspective-sheared coordinates (raw X≈137–1006, Y≈156–592). `lv_drv_conf.h` applies a projective (homography) fit (`EVDEV_H00`–`EVDEV_H21`) computed from the 5-point probe in `tools/calibrator.c` (cross-compiled with `/usr/local/arm/5.4.0/usr/bin/arm-linux-gcc`, run on the board; outputs `/tmp/calib.txt`). The touch device is `/dev/input/event0`. Linear min/max fallback values sit alongside. **Corner error**: the fit extrapolates badly at screen corners — measured ~20-30px too low at the top-left (verified by capturing `cat /dev/input/event0` and mapping raw points through the homography). Mitigation in code: the shared back button is oversized (150x70 at 5,5 in `ui_page.c`) and sub-page content starts below y≈85; keep small/critical controls out of screen corners, or recalibrate with a denser (9-point) probe. To debug touch: BusyBox `timeout` needs `-t SECS` (`timeout -t 40 cat /dev/input/event0 | od -A d -t x1`); `input_event` on this 32-bit ARM is 16 bytes {sec, usec, type, code, value}.
- **Widget parents during screen switches**: before `lv_scr_load(scr)` runs, `lv_scr_act()` is still the **old** screen — any widget created with `lv_scr_act()` as parent inside the page-builder lands on the previous page and vanishes after the switch (this bit `ui_main.c`'s entry buttons). Always pass the new `scr` explicitly as parent; never rely on `lv_scr_act()` inside a builder function. Also: widgets created later draw on top — a big button can silently cover labels aligned into the same rectangle (home net label must stay at `TOP_MID` dx≤60 because the 系统设置 button occupies x≥540).
- **Keyboard widget**: textareas toggle the on-screen `lv_keyboard` via focus/defocus events; the FOCUSED handler must rebind `lv_keyboard_set_textarea` to `lv_event_get_target(e)` or typing goes to the wrong textarea. Buttons take a child `lv_label` for their text (`lv_label_set_text` directly on a btn does nothing).
- **`lv_obj` containers have default theme padding (~16px)**: every child's `lv_obj_align` coordinates are computed against the parent's *content area*, so top-aligned rows shift down and `LV_ALIGN_BOTTOM_*` buttons shift up — the bottom buttons can silently land on top of the last input row (bit the 用药提醒 add-medicine form, 420x260 with 3 rows; the patient form only survived because 320px height left slack). Fix: `lv_obj_set_style_pad_all(form, 0, 0)` right after creating the form (`ui_medicine.c` does this now). Remember `lv_textarea_set_one_line()` also grows a textarea to ~46px despite `lv_obj_set_size(…, 34)`.
- **gslX680 touch can wedge at the electrical level**: symptom — demo renders fine but zero bytes ever come out of `/dev/input/event0`, while `/proc/interrupts` shows the `gslX680` IRQ line firing continuously (~45/s even with nobody touching, and jumping on touch), and `dmesg` shows `i2c-nxp.1: ack was not received` at probe (compare against a good boot's clean `gsl_ts_probe` log). The chip asserts INT but won't ACK on I²C, so the driver drops everything. A plain `reboot` does NOT fix it. Recovery: **cut power for 30–60s and reseat the touch FPC ribbon**, then power on and check `dmesg | grep ack` — if the boot probe is clean, touch is back. The driver is built into the kernel (no rmmod); `unbind`/`bind` via `/sys/bus/i2c/drivers/gslX680/` re-probes but can't fix a NACKing chip. Diagnose by capturing `timeout -t 60 cat /dev/input/event0 | od …` while the user touches — 0 bytes with confirmed touches = hardware, not software.
- **Style/positioning convention**: objects are placed with `lv_obj_align(obj, LV_ALIGN_CENTER, dx, dy)` from screen center and moved above the background image with `lv_obj_move_foreground`.
- **Screen switching**: use `lv_scr_load_anim(new, ..., true)` so the old screen is auto-deleted; NULL out global object pointers (`ui_login_keyboard` etc.) beforehand or they become dangling. LVGL is not thread-safe — background threads must only update shared data under a mutex; UI reads it from `lv_timer` callbacks running in the main loop.
