"""All hooks of the mod firmware: the menu skin (hooks_b) + the SDK system hooks.
   python mod/hooks.py   -> prints the inject.py --hook/--expect arguments (last line)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hooks_b

SYSTEM = [
    (0x8278, 0x6cf8, "hk_present"),    # 0x81BC: queue the finished LCD frame for display
    (0x7d90, 0x6cf8, "hk_present"),    # 0x7D0D: same for HDMI output (1024-wide frames, scaled by hardware)
    (0xfb72, 0xfa50, "hk_keymode"),    # key table set up (boot)
    (0x109ce, 0xfa50, "hk_keymode"),   # key table switched (mode change)
    (0x1435a, 0x123a4, "hk_poweroff"),  # power off started (logo follows): stop drawing overlays
    (0x820c, 0x2b348, "hk_copy"),      # 0x81BC: camera frame -> display frame (freeze)
    (0x82e4, 0x5d9c, "hk_osd"),
    (0x82ea, 0x5fec, "hk_dynosd"),     # 0x81BC: text badges (resolution, speed...): our font
    (0x13296, 0x154e0, "hk_dyn_text"),   # text badge made from a string id: remember the text
    (0x132f4, 0x15564, "hk_dyn_text2"),  # text badge made from a raw string
    (0x130e6, 0x154e0, "hk_dyn_text"),   # message box text (0x13064)
    (0x131e0, 0x154e0, "hk_dyn_text"),   # message box text (0x13130, connect to PC)
    # our menu engine (menu.c): page drawing and the menu keys
    (0x1bfe0, 0x1bf68, "hk_menu_enter"),
    (0x1c356, 0x1b9e4, "hk_menu_ok"),
    (0x1c1e4, 0x1bbe8, "hk_menu_move"),
    (0x1c1aa, 0x1a0e0, "hk_menu_mode"),
    (0x19ce8, 0x19b8c, "hk_menu_page"),
    (0x19f5a, 0x19b8c, "hk_menu_page"),
    (0x1a0c0, 0x19b8c, "hk_menu_page"),
    (0x1a132, 0x19b8c, "hk_menu_page"),
    (0x1a718, 0x19b8c, "hk_menu_page"),
    (0x1ba74, 0x19b8c, "hk_menu_page"),
    (0x1bc9c, 0x19b8c, "hk_menu_page"),
    (0x1bcca, 0x19b8c, "hk_menu_page"),
    (0x1bab0, 0x19a7c, "hk_menu_pagedraw"),
    (0x1baca, 0x19a7c, "hk_menu_pagedraw"),
    (0x1baf0, 0x19a7c, "hk_menu_pagedraw"),
    (0x1bb14, 0x19a7c, "hk_menu_pagedraw"),
    (0x1bb2e, 0x19a7c, "hk_menu_pagedraw"),
    (0x1bb5c, 0x19a7c, "hk_menu_pagedraw"),
    (0x1bb8c, 0x19a7c, "hk_menu_pagedraw"),
    (0x1bb9e, 0x19a7c, "hk_menu_pagedraw"),
    (0x1bbb8, 0x19a7c, "hk_menu_pagedraw"),
    (0x1bc5a, 0x19a7c, "hk_menu_pagedraw"),
    (0x1c74a, 0x8c88, "hk_boot_post"),     # boot screen: ours, drawn into the logo frame
    (0x14466, 0x8c88, "hk_off_post"),      # power-off screen: ours, drawn into the logo frame
    (0x109dc, 0xfbf0, "hk_idle"),          # screen saver / auto off: not while recording, HDMI...
    (0x0f42a, 0x1d8, "hk_off_key"),        # the four power-off posts (0x7006): save why (features/offlog.c)
    (0x0fdaa, 0x1d8, "hk_off_idle"),
    (0x10b0a, 0x1d8, "hk_off_gsensor"),
    (0x10c1e, 0x1d8, "hk_off_battery"),
    (0x109e0, 0xf7e8, "hk_keyscan"),       # hold UP/DOWN in menus: fast repeat
    (0x1c45c, 0x266dc, "hk_remote_log"),   # IR remote key: counts as activity (screen saver, wake)
    (0x1c486, 0x103bc, "hk_remote_play"),  # IR remote Play: OK in the menus
    (0x1c496, 0x1035c, "hk_remote_ok"),    # IR remote keys: through the key map first (features/remote.c)
    (0x1c4a0, 0xf0a4, "hk_remote_up"),
    (0x1c4aa, 0x10484, "hk_remote_mode"),
    (0x1c4b4, 0xf300, "hk_remote_rec"),
    (0x1c4be, 0xf148, "hk_remote_down"),
    (0x13420, 0x1bd9c, "hk_usb_menu"),
    (0x1031a, 0xf3cc, "hk_pwrkey_up"),
    (0x17968, 0x13518, "hk_usb_end"),      # USB session over when the live view takes over (features/idle.c)
    (0x1885a, 0x13518, "hk_usb_end"),
    (0x1f6d0, 0x13518, "hk_usb_end"),
    (0x41eb6, 0x3e940, "hk_uvc_set_events"),  # USB again without restarting (features/usbfix.c)
    (0x133f8, 0x6c90, "hk_usb_frame"),
    (0x134c4, 0x17c38, "hk_pc_mode"),
    (0x2670a, 0x7d838, "hk_logline"),
    (0x1bfa6, 0x1274c, "hk_menu_exit"),  # leaving the menus: menu icons back to the heap (features/encstep.c)  # every firmware log line, copied for C:\RECLOG.TXT (features/sdlog.c)   # PC camera: live picture on the screen too (features/pcview.c)
    (0x223dc, 0x57d70, "hk_usb_start"),
    (0x1e46e, 0x266dc, "hk_reclog"),  # why a recording stopped (features/offlog.c)
    (0x1e532, 0x266dc, "hk_reclog"),
    (0x1e6f6, 0x266dc, "hk_reclog"),
    (0x1e77a, 0x266dc, "hk_reclog"),
    (0x1e7f4, 0x266dc, "hk_reclog"),
    (0x1e802, 0x266dc, "hk_reclog"),
    (0x1eab2, 0x266dc, "hk_reclog"),
    (0x43dec, 0x420e4, "hk_mov_time"),  # video file dates: the clock, not 2002-10-29 (features/movfile.c)
    (0x43df6, 0x420e4, "hk_mov_time"),
    (0x43f34, 0x420e4, "hk_mov_time"),
    (0x43f3e, 0x420e4, "hk_mov_time"),
    (0x440d0, 0x420e4, "hk_mov_time"),
    (0x440da, 0x420e4, "hk_mov_time"),
    (0xddfe, 0xdcf0, "hk_meta"),        # video file tags: no "Generalplus" (features/encstep.c)
    # No audio: OFF. The packer task (0xD354) needs audio frames: without them it writes 6-16 video
    # frames and stalls (device tests 2026-12-13). hk_pack_setup / hk_noaudio kept in encstep.c.
    (0x9ce4, 0x936c, "hk_enc5"),     # which step of video_encode_start failed (features/encstep.c)
    (0x9394, 0xe0b8, "hk_enc6"),
    (0x9408, 0x266dc, "hk_reclog"),  # encoder start: mailbox ack / queue post / return failures
    (0x9414, 0x266dc, "hk_reclog"),
    (0x941c, 0x266dc, "hk_reclog"),
    (0xe104, 0x266dc, "hk_reclog"),  # audio start (0xE0B8): queue post / mailbox ack / return failures
    (0xe114, 0x266dc, "hk_reclog"),
    (0xe11c, 0x266dc, "hk_reclog"),
    (0x9982, 0x45658, "hk_aud_free"),  # ...freed as they were taken (features/audmem.c)
    (0xe33e, 0x9914, "hk_aud_alloc"),
    (0x2c58a, 0x30e64, "hk_adc_settle"),   # mic ADC settle: sleep, not a 5.6 s busy-wait (features/encstep.c)
    (0x2c5a0, 0x30e64, "hk_adc_settle"),
    (0xe0ea, 0x4752c, "hk_aud_ackwait"),   # wait 15 s, not 5, for the audio start's reply
    (0x1eb1a, 0x266dc, "hk_reclog"),
    (0x1eb80, 0x266dc, "hk_reclog"),
    (0x1eb8a, 0x266dc, "hk_reclog"),
    (0x1ed16, 0x266dc, "hk_reclog"),
    (0x1efb8, 0x266dc, "hk_reclog"),
    (0x1f212, 0x266dc, "hk_reclog"),
    (0x1f422, 0x266dc, "hk_reclog"),
    (0x1f78a, 0x266dc, "hk_reclog"),
    (0x1f7c6, 0x266dc, "hk_reclog"),
    (0x1fa84, 0x266dc, "hk_reclog"),
    (0x1fa8c, 0x266dc, "hk_reclog"),
    (0x1fa94, 0x266dc, "hk_reclog"),
    (0x1fab4, 0x266dc, "hk_reclog"),
    (0x1fac4, 0x266dc, "hk_reclog"),
    (0x20582, 0x1fb1c, "hk_room"),         # dashcam behaviours off (features/dashcam.c): room for a video
    (0x20a02, 0x1fb1c, "hk_room"),         #   file without deleting old ones
    (0x20b02, 0x1fb1c, "hk_room"),
    (0x20b14, 0x1fb1c, "hk_room"),
    (0x1ffa6, 0x5a668, "hk_autodel_free"), #   timed delete of the oldest video
    (0x107f8, 0x14354, "hk_hdmi_out_off"), #   HDMI unplugged: back to the screen, no power off
    (0x144d2, 0x38388, "hk_park"),         #   parking mode (G-sensor wake) never armed
    (0x0fe32, 0x3790c, "hk_gsensor_woke"), #   no recording at power-on after a G-sensor wake
    (0x1097a, 0x10510, "hk_rear_poll"),    #   reverse camera not polled     # "power removed" in USB mode: not right after unplugging (features/idle.c)     # USB menu / USB mode loop: no overlays, front keys work
    (0x22968, 0x2268c, "hk_uvc_start"),    # PC camera streaming starts (UVC task)
    (0x22952, 0x2272c, "hk_uvc_stop"),     # ... stops
    (0x22b2a, 0x2272c, "hk_uvc_stop"),
    (0x61618, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x61628, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x631c2, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x631ce, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x63344, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x63350, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x6338e, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x63398, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x633e2, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x633ee, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x6340a, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x63414, 0x6af5c, "hk_jpeg_q"),          # JPEG quality (motion-JPEG task)
    (0x8a02, 0x54abc, "hk_ps_steps"),      # preview set-up 0x88C1: learn the job (zoom, features/zoom.c)
    (0x8b16, 0x54abc, "hk_ps_steps"),
    (0x8a70, 0x54fc4, "hk_ps_cb"),         # ... its interrupt callback: ours in front (frame boundary)
    (0x8b60, 0x54fc4, "hk_ps_cb"),
    (0x17e12, 0x36878, "hk_video_wb"),     # video mode start: the chosen white balance, not auto
    (0x12f2a, 0x12874, "hk_upgrade_save"), # after an SD update: keep the settings (stock resets them)
    (0x1b2e4, 0x11d48, "hk_defaults"),     # Setup > Default setting: + our defaults
    (0x1280e, 0x11d48, "hk_defaults"),     # first boot / damaged settings: + our defaults
    (0x1615e, 0x15564, "hk_pb_name"),
    (0x168f8, 0x8c88, "hk_hdmi_nofile_post"),  # HDMI playback with no file: black, not a blue panel     # playback: file name over the picture
    (0x12ae6, 0x15564, "hk_upg_text"),    # firmware update screen: texts
    (0x12b00, 0x15564, "hk_upg_text"),
    (0x12b16, 0x15564, "hk_upg_text"),
    (0x12f54, 0x15564, "hk_upg_text"),
    (0x12f6c, 0x15564, "hk_upg_text"),
    (0x12f82, 0x15564, "hk_upg_text"),
    (0x13020, 0x15564, "hk_upg_text"),
    (0x12c9a, 0x15134, "hk_upg_tens"),    # firmware update: progress digits
    (0x12cba, 0x15134, "hk_upg_units"),
    (0x8232, 0x60f4, "hk_flags"),        # 0x60F4 wrapper (drops the stock blue panel)
    (0x65e2, 0x6038, "hk_msgbox"),       # 0x60F4 mode 3: the message box, centred
    (0x66c2, 0x5f58, "hk_msgbox2"),      # same, other branch ([0x169D48]==1)        # 0x81BC: live-view status icons
    (0x82c2, 0x73d4, "hk_timer"),      # 0x81BC: recording timer
    (0x82d6, 0x7e38, "hk_stamp"),      # 0x81BC: date / time stamp
]

OVERRIDE = {
    0x199fe: "hk_row_text",                     # row labels of the main pages: label + current value
    0x1a390: "hk_sub_text",                     # sub-menu options: centred on their slot
    0x195f8: "hk_usb_text",                     # USB page rows: our icons + centred labels
    0x18fd0: "hk_usbmode",                      # USB mode screen (after picking a mode): our card
    # date / time editor: our layout of the lines, the selected field, its chip and arrows
    0x1ab18: "hk_dt_text", 0x1ab30: "hk_dt_text", 0x1ab4e: "hk_dt_text", 0x1ab6e: "hk_dt_text",
    0x1ac42: "hk_dt_sel", 0x1ad84: "hk_dt_sel",
    0x1abf2: "hk_dt_chip", 0x1ad18: "hk_dt_chip", 0x1ade2: "hk_dt_chip",   # 0x1ADE2: year last (M/D/Y, D/M/Y)
    0x1ac08: "hk_dt_arrow", 0x1ac1e: "hk_dt_arrow", 0x1ad36: "hk_dt_arrow", 0x1ad4e: "hk_dt_arrow",
    0x1ae02: "hk_dt_arrow", 0x1ae1a: "hk_dt_arrow",
}


# USB replug diagnostics (MOD_DEFINES=USB_PROBE): message loops and set-up steps
if "USB_PROBE" in os.environ.get("MOD_DEFINES", ""):
    SYSTEM += [
        (0x22ba4, 0x4752c, "hk_probe_usb_recv"),   # USB task: wait for a message
        (0x1bdde, 0x324, "hk_probe_ui_recv"),      # USB menu loop: wait for a message
        (0x22c28, 0x22360, "hk_probe_plug"),       # USB task: cable-in set-up
        (0x22c36, 0x22530, "hk_probe_msdc"),       # SD card start
        (0x22be2, 0x229d0, "hk_probe_uvc"),        # PC camera start
    ]


def sites():
    return sorted([(a, o, OVERRIDE.get(a, h)) for a, o, h in hooks_b.sites()] + SYSTEM)

KEEP = ["cfg_set"]   # used by tests / future features

SOURCES = ["ui_menu.c", "strings.c", "osd.c", "sdk/gfx.c", "sdk/mem.c", "sdk/assets.c", "sdk/system.c",
           "features/features.c", "features/crosshair.c", "features/scale.c", "features/usbname.c", "features/idle.c", "features/offlog.c", "features/dashcam.c", "features/usbfix.c", "features/keymap.c", "features/remote.c", "features/motion.c", "features/encstep.c", "features/audmem.c", "features/movfile.c", "features/memstat.c", "features/pcview.c", "features/sdlog.c", "features/zoom.c", "features/uvc.c",
           "features/freeze.c", "features/debug.c", "screens.c", "menu.c", "defaults.c"]

if __name__ == "__main__":
    s = sites(); print(len(s))
    print(" ".join([f"--hook {a:#x}={h} --expect {a:#x}={o:#x}" for a, o, h in s] + [f"--keep {k}" for k in KEEP]))
