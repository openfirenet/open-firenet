# Changelog

## Unreleased

### Fixes
- The bridge now sends each sensor name and value together over USB. If the stove returns a shortened name, the bridge registers the names again, even in standby.

## v6.0.1 (2027-01-01)

### Fixes
- The combustion chamber temperature now keeps updating as the stove cools in standby, even when an INDUO II on firmware 2.28 shortens the sensor name in its full report. Contributed by @blegat. (#198)
- Stoves with firmware 2.25 and older: when the stove stopped answering, the page and the API kept showing the last values until the bridge was restarted by hand. The bridge now restarts by itself after one minute without an answer, as it already did with the other firmware versions. (#199)
- ESP32-S3 Pocket Dongle: "Dim the backlight" did nothing, the firmware cannot drive the backlight of this board. It now darkens the picture instead (0% gives a black screen; the backlight stays on). The brightness setting still has no effect on this board. (#189)

## v6.0.0 (2026-12-21)

### New
- Password for the page and the API (optional, off by default): set it in the Bridge tab, section "Access to the page", or with the installer over USB; the page, the API and wireless updates then ask for it. It never crosses the network (HTTP Digest). A forgotten password is replaced with the installer. (#183)
- Extensions: the firmware can now hold optional modules for sensors added to the bridge, such as the pellet level sensors below. Each one is set up in a new "Extensions" tab of the bridge settings, with shared bus pins for I2C modules, publishes its values in `/api/state` (`extensions`) and over MQTT with Home Assistant discovery, and is described at `/api/extensions`. A module that keeps failing is stopped and started again later. Contributed by @eisi484. (#156)
- Pellet level sensor: a VL53L0X distance sensor wired to the bridge and mounted above the pellets gives the level of the hopper (%), the pellets left (kg) and a low level alert. It is in the release firmware, off until it is enabled in Bridge > Extensions; the README tells how to wire it. Its settings and messages are shown in the language of the page. Contributed by @eisi484. (#185)
- Optional HC-SR04 hopper sensor with a seven-sample median filter. Configure the empty and full distances and low-level threshold in Bridge > Extensions. The dashboard, API, MQTT and Home Assistant report the fill level and alert. Contributed by @Nounours-82. (#186)

### Changes
- The stove model 30 is shown as PARO 2 (the PARO from serial number 231513409 on). Its MultiAir is an option: when it is fitted, use the link "My stove has MultiAir" to show its settings. (#189)
- The amber banner of the web page shows every warning the stove reports, by name: door open, flue gas flap open, pellet lid open, not enough low pressure and the others, instead of only the pellet lid. (#189)
- The bridge's screen names the stove's error and warning in its alert (for example "Not ignited", "Door open", "Flue gas flap open") instead of a code or only the pellet lid. (#189)
- The stove error banner of the web page names every error the stove reports, also on firmware 2.26 to 2.29 (where it named only "pellet tank empty" and showed the others as a number), with the same words as the Home Assistant integration. (openfirenet/open-firenet-ha#88)

### Fixes
- The exchange log (`/log`) and the diagnostic file no longer hold the Wi-Fi network and password, or the update password, sent over USB by the installer.

## v5.4.0 (2026-12-10)

### New
- Thermostat power level (1 to 4, one of the stove's thermostat settings): Stove > Settings shows it and sets it in a "Thermostat" card, together with the room temperature offset (the former "Room temperature offset" card), for stoves with firmware 2.25, 2.28 and 2.29. The API returns it as `thermostat_power_level` in `/api/state` and `/api/controls`, and accepts it under that name. On 2.28 and 2.29 it was not read or sent before. (#175)
- The stove's lifetime counters of ignitions and of on / off cycles are published as `ignition_count` and `on_off_cycles` in `/api/state` and over MQTT, with Home Assistant discovery entities. Proposed by @TCMPK.
- Stoves with firmware 2.25 and older: the page now names the stove's errors (no pellets, not ignited, flame sensor defect, not enough low pressure, ...) instead of showing a number, and shows the banner when the pellet lid is open. The external request input (`external_request`), the active warnings (`warning_code`) and the stove's error counters (in the raw values) are now read too. The API tells these stoves apart with `numeric_link`.

### Fixes
- Stoves with firmware 2.28 and 2.29: the bridge sent its Wi-Fi status to the stove (the Wi-Fi icon on the stove panel) only once, and only when it got its address after the link with the stove was up. It now sends it after each link with the stove, again when the address or the network changes or the signal moves by 10 dBm or more, and every 5 minutes, with the measured signal strength instead of a fixed value. (#176)
- Stoves with firmware 2.28 and 2.29: after the stove reset its link while the bridge stayed powered, the bridge could keep polling a stove that no longer answered with its values, and commands failed until the bridge was restarted. The bridge now starts the link again and registers its names again.
- Stoves with firmware 2.28 and 2.29: each time a single value changed, the bridge asked the stove for its whole list of values again. It now keeps the values it has and updates the one that changed. While the stove burns, the full list is still asked for every 10 seconds, so that the flame temperature, the fans and the auger follow the ignition and the burn-off; when the stove is off or waiting, they are updated about once a minute, as the stove sends them.
- Stoves with firmware 2.25 and older without a room sensor: the room temperature was shown as 1024 °C. It is now shown as unavailable, as on the other firmware versions.

## v5.3.0 (2026-12-02)

### New
- The stove's external request input (the contact a room thermostat or an interlock is wired to) is published as `external_request` in the API and over MQTT (`openfirenet/sensors/external_request`), with a Home Assistant discovery entity. (#163)

### Fixes
- `flash.sh`: flashing over USB failed with esptool 4 (the version of Ubuntu 24.04 and Linux Mint 22) with "invalid choice: 'default-reset'". It now works with esptool 4 and 5. (#163)
- Stoves with firmware 2.25 and older: the stove model, its firmware version and the counters (pellets burnt, hours of heating, ignitions, on / off cycles) are now shown, on the page, in the API, over MQTT and in Home Assistant, with the kg left until the service. (#162)

## v5.2.0 (2026-11-26)

### New
- Wired Ethernet on the Waveshare ESP32-S3-ETH board. In Bridge > Network, the Connection setting chooses between Wi-Fi and Ethernet, with "Save & Reboot" and a double confirmation, as it is only meant for that board. In Ethernet mode the Wi-Fi settings are hidden; if the cable gets no address within 20 seconds, the Open-Firenet-Setup hotspot opens so you can switch back. Saving a Wi-Fi network from the page or the installer switches back to Wi-Fi. By @blegat. (#154)

### Changes
- MQTT: the status "waiting for Wi-Fi" is now "waiting for network". By @blegat. (#154)

### Fixes
- Bridges with PSRAM and a screen (seen on the LilyGO T-Dongle-S3 Plus): with the screen on, the board ran about 15 °C hotter than with it off, and one watchdog restart was seen. The screen picture now stays in the chip's own memory and is sent to the screen only when it changes. By @openfirenet.

## v5.1.0 (2026-11-15)

### New
- ANIMO stoves are shown under their own model name on the page, in the API and over MQTT: AVITO, AVITO SLIM, AVITO RAO, ADEVO, PURE, ADUO, AMITO, ARONDO and ADUO 2. Until now only the PURE was; the others showed the name of the RIKA model with the same number. By @openfirenet, with the help of @RemixQ, whose ANIMO PURE showed how the stove tells its make (#112).

### Fixes
- MultiAir on ANIMO stoves: the settings show by themselves on the ANIMO AVITO, PURE and ADUO, which ANIMO sells with MultiAir as an option, and no longer on the other ANIMO models whose number matched a RIKA MultiAir model (the ADEVO showed them as a ROCO MULTIAIR). On any other stove with MultiAir, the link "My stove has MultiAir: show its settings" stays. By @openfirenet.
- Bridge > Screen: choosing the ESP32-S3 Pocket Dongle asked to confirm the LilyGO T-Dongle-S3; both questions now name the board you chose, and the warning above the choice names both boards. The Spanish texts no longer call the bridge "tecla". By @openfirenet.

## v5.0.0 (2026-11-15)

### New
- ESP32-S3 Pocket Dongle (ESP32-S3 with 8 MB of PSRAM and a 0.96" colour screen): its screen can be switched on in the Bridge tab, Screen, by choosing "ESP32-S3 Pocket Dongle" as the board with a screen. It shows the same screens as on the LilyGO T-Dongle-S3. By @openfirenet.
- Boards with octal PSRAM (8 or 16 MB), such as the Pocket Dongle: a PSRAM version of the firmware is published next to the standard one (`open-firenet-factory-psram.bin`, `open-firenet-ota-psram.bin`). On such a board it keeps the exchange log in PSRAM (256 kB by default) instead of the internal memory, which leaves more of it free. Why: on boards without PSRAM, the screen, MQTT and the secure connections used for updates all share the small internal memory. On a LilyGO T-Dongle-S3 it ran out (#121, #125), and the screen now has to be paused or switched off while the bridge checks for or downloads an update. The PSRAM gives them room. The standard version still runs on these boards, without their PSRAM or their screen. By @openfirenet, with the help of @StephaneM74, whose reports and tests on a LilyGO T-Dongle-S3 showed the memory running out (#121, #125).
- On a board with octal PSRAM (8 or 16 MB), the firmware update of the page installs the PSRAM version, also when the board runs the standard one. Boards with quad PSRAM (2 MB, such as the ESP32-S3FH4R2 chips) are not supported by the PSRAM version: they keep the standard one, and the Diagnostics tab shows their PSRAM as "quad, not supported".
- `/api/state` tells which version runs (`device.firmware_variant`: `standard` or `psram`), whether the chip has PSRAM and how much (`device.hardware_psram`, `device.hardware_psram_size`), whether the PSRAM version can use it (`device.psram_build_supported`), and the PSRAM the firmware uses (`device.psram_size`, `device.free_psram`). The Diagnostics tab shows the memory and the PSRAM.

### Changes
- Stoves on firmware 2.25: the bridge now sends a start even when the stove is still hot after a stop. The stove waits by itself until it has cooled down enough (139 °C at the flame sensor) before it ignites. Before, the bridge refused the start with "not accepted" until the flame sensor was under 100 °C. (#143) By @openfirenet, with the help of @ogushida-hue.

### Fixes
- Diagnostic file: the Wi-Fi name is now also masked in the stove's status frames of the log section, where the stove echoes it in another form than the bridge sent. (#145) By @openfirenet, with the help of @davidterranova.

## v4.9.1 (2026-11-03)

### Fixes
- The Save, Install and similar buttons of the page (Weekly schedule, Wi-Fi, access, MQTT, Screen, firmware update) were shown as large squares in 4.9.0, with their label cut in two; they have their usual shape again. Only the start / stop button of the state card is square.
- The language menu of the page shows the Spanish flag instead of a grey square.

## v4.9.0 (2026-11-02)

### New
- First step towards stoves on firmware 2.25 (SUMO, SONO, INDUO), which do not understand the text frames of the other firmware versions. When such a stove has sent its start-up probe and nothing was acknowledged, the bridge now sends one acknowledgement and reads the stove state, temperatures, input states and its settings in the stove's own numeric format, and shows what the stove answers (state, room and flame temperature, inputs) on the page, in the API and over MQTT, and in the exchange log when a value changes. It can start the stove (only when it is off, cold and without error) and stop it, and set the mode (manual, automatic, comfort), the power of the manual mode (30 to 100 %, steps of 5), the room set point (14 to 28 degrees) and the reduced set point (12 to 22), the frost protection (on or off, 4 to 10 degrees) and the power level of the room thermostat settings (effect not known) (1 to 4), from the page, the API and MQTT; the stove does not confirm a command, so the bridge reads the value back and shows it. The mode, the manual power, the room set point, the stop and the weekly schedule were tried on a stove; the start and the other settings were not. The room temperature has whole degrees only. The comfort and reduced set points, the mode and the frost protection of the stove are shown too. Please send the diagnostic file if you try it. (#110)
- Stoves on firmware 2.25: the weekly schedule can be read and set, one time range per day (the stove gives no access to its second range) and switched on and off. The page hides the second slot, `/api/schedule` and `/api/state` tell how many slots a day the stove takes (`slots_per_day`, `schedule_slots_per_day`), and the daily ranges are also given as `day_ranges`. The switch of each day cannot be read or set. (#110)
- The Stove page can be arranged: "Customize the cards" lets you move every block (the state with the start button, the metric cards, the controls) by dragging it with the mouse or with arrows, make them narrower or wider, hide the metric cards, and choose 4 to 8 columns (the page gets wider on a large screen). The page is a list of lines, each with its own columns where blocks stack, so cards can sit in a column beside the controls, which keep at least their usual width; a strip between lines starts a new one. "Reset" puts everything back. While you arrange them, the rest of the page (stove button, controls, tabs) is locked so nothing can be changed by a stray tap. The layout is kept in your browser only. Tried in a headless browser on the example data, not on a stove.
- A stove error now shows a red banner at the top of the page, and error code 1 is shown as "Pellet tank empty" instead of "Code 1", on the page and on the key's screen (in the four languages).
- Spanish translation of the bridge page.
- The key's screen can be set to Spanish (Screen language, in the Bridge tab).

### Fixes
- The eco mode can now always be switched off. Before, the button was greyed out once the stove reported the mode as no longer possible, so a stove stuck in eco mode kept asking for a log. (#131)

## v4.8.2 (2026-10-28)

### Changes
- The health line "Last restart" of the Diagnostics tab is now "Last restart reason" (in the four languages), so it is clear that it tells why the bridge last restarted, not whether it did.

### Fixes
- After a restart of the bridge, the pellets consumed, pellet operating hours, split log time and service countdown stay unknown until the stove has sent them, instead of showing 0. In Home Assistant the 0 was counted as a reset of the counter, which broke the statistics and any pellet stock tracking built on it. (open-firenet-ha#64)
- The "crash:" line of the diagnostic file now formats the task and failure address on one line instead of showing "[object Object]".

## v4.8.1 (2026-10-26)

### Fixes
- Checking for a firmware update no longer fails with "download: net connection refused" on a bridge with the screen when MQTT is on: the screen is switched off for the few seconds of the check, which frees the memory the secure connection to GitHub needs. (#125)
- A bridge that runs out of memory while publishing to MQTT no longer restarts: it skips that publication and tries again a second later. (#121)
- MQTT publishing uses much less memory: the bridge no longer makes several copies of the whole state every second, nor keeps a copy of every published value. This lowers the risk of running out of memory on the LilyGO T-Dongle-S3. (#121)

## v4.8.0 (2026-10-26)

### New
- Combined (pellet and split log) stoves: the page shows a "Split log running time" card and the key's screen a "Log hours" screen, from the stove's split log running time (`log_runtime` in minutes and `log_runtime_hours` in the API, also over MQTT). Nothing is shown on a stove that reports no split log time. (#119)
- The diagnostic file (and `/api/state`, under `health.crash`) now says where the bridge crashed the last time it did: the task, the address of the failure and the call stack. Please send the diagnostic file after a crash, before restarting anything. (#121)

### Fixes
- If the stove had accepted the bridge and then refuses it (it answers "0" to every probe), the bridge now restarts after 5 minutes instead of staying on "waiting for the stove" until it is unplugged; the restart reason is shown as "stove_lost". This is a safety net: the cause of the stove's refusal is not known. (#121)

## v4.7.0 (2026-10-21)

### New
- Bridge > System: choose the size of the history of the exchanges with the stove, 16 kB (new default) or 32 kB. 16 kB leaves 16 kB more memory free, which matters on the LilyGO T-Dongle-S3 with its screen; 32 kB keeps twice as much history when you look for a problem. Applied at the next restart.

### Changes
- The main loop of the bridge has a larger stack (12 kB instead of 8 kB): it had only 1.3 kB left at rest on the LilyGO T-Dongle-S3.

### Fixes
- Installing an update from the page on a bridge with the screen switched on no longer ends in a restart or a "download interrupted" error: the screen is paused during the download, which needs the memory it uses. It comes back when the update fails.

## v4.6.0 (2026-10-20)

### New
- The screen of the LilyGO T-Dongle-S3 speaks English, French, Italian or German: choose it in Bridge > Screen. The first time, it takes the language of the page.
- The screen of the LilyGO T-Dongle-S3 can be rotated by 180 degrees: tick "Rotate the screen by 180°" in Bridge > Screen (#114).
- The screen of the LilyGO T-Dongle-S3 wakes up when the stove changes state (it starts, stops...), not only on a press or an alert.

## v4.5.0 (2026-10-20)

### New
- **Small screen support (LilyGO T-Dongle-S3).** Off by default, switched on in Bridge > Screen by choosing the board (asked twice, then a restart); a "Screen on" switch then turns the screen and its backlight off while locking the screen settings: the pins of other boards may be wired to something else, so the screen is never driven by guesswork. The key shows the animated Open Firenet logo while it waits for the stove, then one value per screen in turn (the logo itself can be one of the screens): stove state (with the flame following it), room temperature and target, flame temperature, power (or the target temperature in comfort mode), address, pellets until service, running hours, Wi-Fi, MQTT and firmware version. The BOOT button moves to the next screen; a stove error, an open hopper, a silent stove or a lost Wi-Fi takes the whole screen. The backlight level is a setting (half brightness by default), and it can be lowered after a chosen time without a press of BOOT or an alert. The serial command `SETDISPLAY:none` switches it off again without the page.
- **Bridge > Screen** (after System): choose which screens are shown, drag them or use the arrows to put them in order, and set the time per screen. Each card is drawn as the key draws it. Changes are applied together with the Apply button. The choice is kept after a restart (`/api/display`).

### Changes
- The icons of the page (stove state, cards, tabs and buttons) are now drawn by the page itself instead of emojis, so they look the same on every phone and computer: line icons in colour, and the flame at the top follows the stove: an outline at ignition, filling at start-up, the colours of the logo when heating, fading at burn-off. Nothing is loaded from the internet, so the page looks the same on the bridge's own Wi-Fi. The language list shows FR / EN / IT / DE instead of flag emojis, which Windows does not display.

### Fixes
- A stove set to the ANIMO make (sensor "fabNumber" = 2) and reporting model 5 is now shown as "ANIMO PURE" instead of "ROCO RAO" (#112). The API has a new `stove.brand` (`RIKA` or `ANIMO`) next to `model_name` (`PURE`); for an ANIMO model the bridge does not know yet, the model name stays the RIKA one.
- Bridge > System: the update interval is greyed out and empty while "Check automatically for updates" is off; ticking the box fills it with the last choice (24 h at first) and saves it. Before, the interval box could be empty and the choice was refused.
- Bridge > System: "Checking GitHub for updates..." now appears at once when you click "Check", instead of a short flash of the previous message first.
- Bridge > System: the automatic update settings and the delay between frames now show "Saved" (or "Could not save") next to the setting, as the Wi-Fi power saving does.
- Diagnostics: the sensor filter shows the real number of sensors the stove reports instead of a fixed "53".

## v4.4.0 (2026-10-17)

### New
- **Self-update from GitHub.** The bridge can check for new official firmware releases directly on GitHub and install them with one click from the System tab. The update is cryptographically verified (Minisign Ed25519 signature and SHA-256 hash table) before installation, cannot downgrade to an older release, and refuses to install unless the stove is switched off. For offline or isolated local networks, background checking is disabled by default and generates zero internet traffic.
- Over MQTT, the bridge publishes the 14 heating schedule time slots (`heatTimeMon1` to `heatTimeSun2`) under `<base>/schedule/...` and in `<base>/state`, so that automation systems using MQTT can read the schedule configured on the stove. (#87)

## v4.3.1 (2026-10-14)

### Changes
- The Wi-Fi settings and the update password sent over USB by the installer are saved without restarting the bridge. Unplug the bridge and plug it into the stove (or plug it in again) for the Wi-Fi settings to be used. Installers up to 1.11.2 still say the bridge restarts: it does not.
- A new update password is asked at once. A removed one is still asked until the bridge restarts.
- MQTT: the air flaps sensors (position and target) are ordinary sensors in Home Assistant and no longer filed under "Diagnostic". (open-firenet-ha#42)

### Fixes
- On Windows, saving the Wi-Fi settings over USB could end on an error ("os error 22" or "433"): the bridge restarted while the installer was still reading its answer.
- The update password can also be sent on the USB port of the bridge, not only on its debug port.
- After a firmware update, a browser could keep showing the page of the previous version, with missing texts (for example "Split Log Check" in English on a German page). The bridge now tells the browser to check for the current page each time. (#105)

## v4.3.0 (2026-10-12)

### New
- **The Bridge page has three tabs** instead of one long page: Network (Wi-Fi, power saving, access to the page), MQTT, and System (information about the bridge, delay between frames, restart). The tab you chose is remembered.
- The delay between frames, which was under "Advanced" in the Diagnostics tab, is now in the System tab, and is written in the diagnostic file.

### Fixes
- The "Scan" button of the Wi-Fi form often left the list on "Scanning..." without any network: the page asked for the result once, too early. It now waits for the scan to finish.
- The hint "If the button does nothing, open http://192.168.4.1" was shown all the time under the Wi-Fi form. It is now shown only while the bridge runs its own setup network, where it applies.
- Now and then the bridge lost part of a message of the stove: some values stayed a few seconds behind, and names cut in two (such as "gridMotoerviceCountdown") appeared in the table of all values. The bridge now has room for the whole message. The Diagnostics tab reports the bytes lost, if any.

## v4.2.0 (2026-10-12)

### New
- **Actual heating power.** The bridge reports the power the stove really runs at (`sensors.power_actual_percent`, MQTT sensor "Actual Heating Power"). In comfort mode the stove sets it itself from the room temperature, so it differs from the power setting. It is 0 when the stove is not heating.
- **The stove page is simpler.** The cards at the top only show their value, all at the same height, with short titles. Running time, the pellets left before service and the number of ignitions have their own cards. In comfort mode the setpoint is shown beside the room temperature ("20.5 °C → 20°").
- **Minus and plus buttons** beside every slider, handier than the slider on a computer.
- **"Apply" buttons** are only active when the value was changed, and show "Sent ✓" once the order is sent.
- The regulation mode and MultiAir speed buttons, which send their order at once, turn green for a moment when it is sent.

### Fixes
- On a phone the on/off button had no icon, and in some apps (the page opened inside another app) pressing it did nothing: the confirmation was a browser dialog that those apps do not show. The page now asks for the confirmation itself, also for "Restart" and "Forget Wi-Fi".
- The "Power" card showed the last power of the stove when it was not heating (for example 44 % in standby). It now shows 0.
- The setback temperature is set in whole degrees, which is what the stove stores.

## v4.1.1 (2026-10-11)

### Fixes
- Firmware 2.28: Home Assistant could not add the stove ("Unexpected error"). The bridge decoded the Wi-Fi name returned by the stove as if it were encoded, which it is not on this firmware, and produced a character that is not valid text; Home Assistant then refused the whole answer of `/api/state`. The name is now kept as the stove returns it. (open-firenet-ha#38)
- The answers of the API are always valid text, whatever the stove sends: a character that is not is replaced by "�". (open-firenet-ha#38)

## v4.1.0 (2026-10-10)

### Breaking changes
- The stove is reported as "Off" (state `off`) when it is switched off, and as "Standby" only when it is switched on and waits for a heat demand. Both used to be reported as "Standby": **an automation or a script that tests the state `standby` to know that the stove is off must now test `off`.** (#89)

### Fixes
- Combined wood and pellet stoves: the states of wood operation are now named instead of "Unknown": "Split Log Check" (state `splitlog_check`), "Split Log" (`splitlog`), "Put On Split Logs" (`splitlog_refuel`) and "Do Not Put Logs" (`splitlog_no_refuel`), which an automation can use, and the stove is reported as burning in split log mode. The last two follow the combustion chamber temperature as the stove's own screen does (300 to 350 °C, and below 300 °C). Read on an INDUO on firmware 2.30. (#89)
- Web page: the MultiAir settings are now shown for a CONNECT too, a model RIKA sells with one or two MultiAir outlets.

## v4.0.0 (2026-10-08)

### Features
- Wi-Fi power saving is now a setting of the Bridge tab. It stays on by default, as it has always been: the bridge runs cooler and draws less power, and an answer can wait up to a quarter of a second. Switch it off if your bridge often loses the Wi-Fi or if you want it to answer faster; the change applies at once. (#82)
- Optional password for wireless updates. Set it, or remove it, with the installer while the bridge is plugged into your computer; the installer then asks for it at each wireless update. Without it, nothing changes. A full flash over USB removes it. (#77)

### Changes
- The web API now answers only the bridge's own page and programs on your network (Home Assistant, the installer, scripts). A page of another website opened in a browser on your network can no longer read the bridge's state or send it commands. Nothing changes for normal use. **If you open the bridge, or have set up Home Assistant, with a name given by your router (for example `open-firenet.lan` or `open-firenet.fritz.box`) or a domain of your own:** the bridge now only answers at its IP address and at `open-firenet.local`. The page tells you so and gives the address to use; add your name once in the Bridge tab, new section "Access to the page", and it works again. (#77)
- `/api/restart` only accepts POST (the web page already used it). (#77)
- Web page: the names of the Wi-Fi networks found around are shown as plain text, whatever characters they contain. (#77)

### Fixes
- Wi-Fi: the bridge now rejoins your network by itself after a drop (router restart, access point update, weak signal). It used to stay off the network until it was restarted. (#82)
- Wi-Fi: after a power cut, when the bridge starts before your router, it keeps trying to join your network while its setup access point is up, and leaves setup mode as soon as the network answers. It used to stay in setup mode until it was restarted. (#82)
- Firmware 2.28: changes of the heating schedule, frost protection, eco mode and room sensor offset are now sent to the stove. The page showed them as applied, but they never reached it. (#4)
- Web page: the MultiAir settings are now shown for a SONO. On any other model that is not known as equipped, a link "My stove has MultiAir: show its settings" brings them up. (#4)
- Wi-Fi: when a password is set, the bridge only joins an encrypted network. It no longer accepts an open access point that shows the same name as yours. A network without password still works as before; a network still protected by the old WEP is no longer joined.
- A command received in the first seconds after the bridge starts, before the stove has sent its settings, could write wrong settings to the stove (for example switch it on). The bridge now refuses commands until it knows the stove's settings, and answers "stove not ready"; Home Assistant and scripts simply retry. (#77)
- Commands are only accepted on POST and PUT. (#77)
- A Wi-Fi network whose name contains a quote or a backslash, yours or a neighbour's, no longer breaks the page or the list of networks. (#77)

## v3.7.0 (2026-10-08)

### Features
- Diagnostics tab: a "Bridge health" card shows how the bridge itself is doing: cause of the last restart, free memory and its lowest value, chip temperature, Wi-Fi signal and disconnections, time since the last message from the stove, and how many times the link with the stove was established and lost. The same values are in `/api/state` (`health`) and over MQTT (`<base>/health/...`), so Home Assistant can keep their history and raise alerts. (#74)
- Diagnostics tab: a "Diagnostic file" button downloads a single file to attach to a report, with the bridge health, the link, every value and the exchange log. Its name carries the version and the date, and the Wi-Fi name and the MAC address are masked in it. (#74)

## v3.6.1 (2026-10-07)

### Fixes
- Firmware 2.28: the stove no longer shows "FIRENET UPDATE" instead of linking. The bridge now announces its version in a single USB message; sent in two pieces, this stove recorded a wrong version and asked to update the stick. (#4)
- Stove link: when the stove refuses a message after having accepted the bridge, the bridge no longer floods it with about 20 detection messages per second, and no longer sends it the detection messages meant for other firmware versions. (#4)

## v3.6.0 (2026-10-07)

### Features
- Web page: Italian translation (contributed by @lupin28). (#65)
- The bridge reports the size of its update slot (`device.ota_slot_bytes` in `/api/state`), so the installer can tell when a firmware is too large for a wireless update instead of failing silently. (open-firenet-installer#16)

## v3.5.0 (2026-10-06)

### Features
- MQTT: optional encrypted connection (TLS). The broker's certificate is checked against the public authorities, or against your own authority if you paste its certificate, for a home broker with a self-made certificate. (#54)

### Fixes
- MQTT: after a connection, the bridge no longer queues all its messages at once, which used a lot of memory for a few seconds; and changing the MQTT settings no longer freezes the web page for several seconds.
- The log of the exchanges with the stove keeps about the last 32 kB instead of 48 kB, to leave more free memory.

## v3.4.0 (2026-10-06)

### Features
- MQTT: optional Home Assistant discovery. With the option ticked in the Bridge tab, the stove appears by itself in Home Assistant through its MQTT integration, without installing anything: thermostat, heating power, schedule, frost protection and eco mode switches, and the sensors. Off by default; leave it off if you use the Open Firenet integration. (#54)
- The REST API is now described in an OpenAPI file, `openapi.yaml`: every endpoint, field, type, unit and range, usable with documentation tools and client generators. (#61)

### Fixes
- Web page: the Save button of the MQTT settings now tells what happened ("Saved" or "Not saved"); it used to give no sign at all.
- Web page: the emblem next to the title and the browser tab icon are now the actual Open Firenet logo, instead of a simplified drawing, and "Firenet" in the title carries the orange gradient of the logo.

## v3.3.1 (2026-10-05)

### Fixes
- The name is written "Open Firenet" everywhere, as on the logo, without the hyphen: web page, documentation, and the name reported by `/api/state` and `/api/version`. The Wi-Fi network created for the first setup keeps its name, `Open-Firenet-Setup`.
- Web page: the hint under the Wi-Fi form ("If the button does nothing, open http://192.168.4.1...") is now shown in the language of the page instead of in French and English at once.
- Web page: on a first visit the page uses the language of your browser (French, German, or English for any other) instead of always starting in French.

## v3.3.0 (2026-10-04)

### Features
- Web page reorganised into three tabs at the top: **Stove** (the dashboard and controls, unchanged), **Bridge** (Wi-Fi, MQTT, restart) and **Diagnostics** (link with the stove, exchange log, all values, and the frame delay under "Advanced"). Each tab has its own address (`/#bridge`, `/#diagnostics`), the page opens on Bridge during the first Wi-Fi setup, and the "stove does not answer" banner links to Diagnostics. The stove model, its firmware version and the link state are now shown in the dashboard, and the Stove tab carries a green or grey dot. (#55)
- MQTT support, optional and off by default, for home automation systems other than Home Assistant (Jeedom, openHAB, Node-RED, Domoticz...). The bridge publishes the stove state to your broker (one JSON message, and one topic per value) with its availability, and accepts the same commands as the REST API (on/off, mode, power, target temperature, MultiAir, schedule...). Set it up in the Bridge tab of the web page; see the MQTT section of the README for the topics. (#52)

### Fixes
- Target temperature: a value with a half degree (21.5 °C), sent through the REST API or MQTT, is rounded to the whole degree, as the stove sets its target in steps of 1 °C.
- `/api/state`: the stove model, its firmware version and build are `null` until the stove has sent them. They used to default to a DOMO on firmware 2.29, which looked like real data when the bridge was not linked to the stove at all.

## v3.2.0 (2026-10-03)

### Features
- The web page now tells why there is no link with the stove: bridge not connected to the stove over USB (wrong port on the board, charge-only cable, stove off), or connected but the stove stays silent. `/api/state` reports the same under `usb` (`host_connected`, `rx_bytes`).
- Web page header: the Open Firenet version is shown next to the title, and a single badge gives the stove model, its firmware version and the link state (e.g. "DOMO v2.29 connected"). The badge turns grey when the stove is not connected.

### Fixes
- Stoves on firmware 2.28 (e.g. LIVO): the link works again. v3.0.0 and v3.1.0 talked to these stoves in the wrong message format, so the stove never answered and showed UW29.
- Web page header on phones: the title and the badge are no longer split over two lines.
- Web page: while no data has been received from the stove, the page says "Waiting for the stove" and greys out the values and controls, instead of showing a DOMO in standby with zero values.

## v3.1.0 (2026-10-02)

### Features
- Stoves on firmware 2.26 / 2.27 (e.g. INDUO): the heating schedule, frost protection, room sensor calibration and eco mode can now be changed too, not only on/off, mode, power and temperature.

### Fixes
- Web page, "Counters & maintenance" card: the two counters no longer overlap on wide screens, and their labels are clearer ("Running time: … h", then "Service in: … kg" right above its bar).
- Web page: the service bar is now a gauge of what is left before the next service, based on the interval reported by the stove (700 kg when it reports none). It turns orange below 20 %, and hovering it shows the figures.
- Web page, Settings tab: at most two cards per row; the eco mode card now sits on its own row below frost protection and room temperature calibration.
- Stoves on firmware 2.28 (e.g. LIVO): commands are sent in the short form again (on/off, mode, power, target temperature), as on 2.26 / 2.27. Since v3.0.0 they received the long form meant for firmware 2.29.

## v3.0.0 (2026-10-01)

### Features
- Support for stoves running mainboard firmware 2.26 / 2.27 (e.g. INDUO): the link comes up and every stove value is read. On these stoves, on/off, mode, heating power and target temperature can be changed; the other settings (schedule, MultiAir, frost protection, offset) are read-only for now. Stoves on firmware 2.28 are detected but not supported yet.
- The stove type is detected automatically at startup (firmware 2.29, 2.28 or 2.26 / 2.27), nothing to configure.
- Every stove value now has a meaningful name, aligned with the official Rika names: warnings (`statusWarning`), air flaps (`airFlaps`, `airFlapsTarget`), error counters, display versions, and more.
- Eco mode switch in the web page (Stove controls > Settings), enabled only when the stove reports that eco mode is possible.
- Eco mode can be read and changed: `eco_mode` / `eco_mode_possible` in `/api/state`, `ecoMode` in `/api/controls` (firmware 2.29; read-only on 2.26 / 2.27 for now). Settings now use their official Rika names too (`ecoMode` instead of `reserved6`, `debug0`…`debug4`).
- `/api/state` now reports the warning code (`warning_code`), the air flap position and target in % (`air_flaps_percent`, `air_flaps_target_percent`), and whether a room sensor is connected (`room_sensor_connected`).

### Breaking changes
- Removed the legacy endpoints `/api/status`, `/api/sensors` and `/api/arm`, and the duplicate routes `/restart` and `/reset-wifi`: use `/api/state`, `/api/restart` and `/api/forget` instead. The old `docs/api-explorer.html`, which relied on them, is removed too.
- The reply to `POST /api/controls` is now a short acknowledgement (`ok`, `on`, `mode`, `target_temperature`, `power_percent`); read `/api/state` for the full state.

### Fixes
- Smaller firmware (about 130 KB less flash, more room for future updates): the web page is stored compressed, and the command parsing of the API was rewritten around a single table.
- More free memory on the bridge: the debug log (CDC Logs tab, `/log`) keeps 48 KB of history, with repeated lines merged into one.
- Stoves without a RIKA room sensor no longer show 102.4 °C: the room temperature is reported as unavailable (`null` in the API, `--` on the web page).
- The link no longer restarts every minute while the stove is idle: the stove only sends changes, so the bridge now checks regularly that it still answers.
- Default delay between two frames sent to the stove lowered from 600 ms to 150 ms, for faster reactions (still adjustable from 50 to 600 ms in the Logs tab; a value you already set is kept).
