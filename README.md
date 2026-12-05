<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Clean up your PS5, no reinstall, no reset">

🇬🇧 **English** · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md)

**Clean up your PS5 like freshly set up – no reinstall, no reset.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2013.60-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![License](https://img.shields.io/badge/License-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Download PS5 Cleanup 1.5](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>One file is enough: <code>ps5cleanup_v1.5.elf</code>. Optional: the app with its own tile, <code>PS5Cleanup_App_1.5.zip</code>.</sub>

<sub>Runs on PS5, PS5 Slim and PS5 Pro with firmware 4.03 to 13.60 – details under <a href="#compatibility">Compatibility</a>.</sub>

</div>

<div align="center">

[At a glance](#at-a-glance) · [How to use](#how-to-use) · [Feedback](#feedback) · [Community](#community-en)

<img src="bilder/1.4/ergebnis-en.jpg" width="100%" alt="PS5 Cleanup after scanning: what is on the PS5">

<sub><b>After scanning:</b> what is on your PS5, by area – games, apps, saved data, trophies, screenshots &amp; videos. Nothing was changed.</sub>

</div>

<details>
<summary><b>📸 More screenshots</b> (select, clean up everything, done – click to expand)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/1.1/auswahl-en.jpg" alt="Selecting entries in PS5 Cleanup"></td>
<td width="33%"><img src="bilder/1.1/alles-bereinigen-en.jpg" alt="Clean up everything: what is freed per drive"></td>
<td width="33%"><img src="bilder/1.1/fertig-en.jpg" alt="Done screen with feedback"></td>
</tr>
<tr>
<td><b>Select:</b> every entry with its tile picture, drive and size. On the right: what will be deleted and what happens afterwards. Nothing is ticked beforehand.</td>
<td><b>Clean up everything:</b> what is freed per drive – with a clear warning when the games on the M.2 are deleted too. Nothing is deleted until you type DELETE.</td>
<td><b>Done:</b> what was deleted, the log on the USB drive and feedback via QR code.</td>
</tr>
</table>

<sub>The app runs in English, German, Spanish and Portuguese – switch the language on the start screen.</sub>

</details>

## What is it?

**PS5 Cleanup** brings a jailbroken PS5 back to a freshly-set-up state – without reinstalling or resetting the system software. It runs **directly on the PS5** (`ps5cleanup_v1.5.elf`, own home-screen tile – optionally as an app, no PC and no Homebrew Launcher needed, DualSense on your TV – or in a browser on your phone or PC), lists everything with readable names and deletes only what you select – single games, saved data and trophies, or everything at once. Available in **English, German, Spanish and Portuguese** (starts in your PS5's system language if it is one of these, otherwise in English; Square on the start screen switches the language).

## At a glance

| 🧹 Clean | 🛡️ Safe | 🎮 On your TV or in a browser |
|---|---|---|
| Tiles, apps and games are removed by Sony itself – no empty tiles, no database rebuild | Jailbreak entry points and PS4 games are protected. Nothing is deleted until you confirm | Own home-screen tile, controlled with the controller – or in a browser on your phone or PC. The ELF needs no FTP and no USB drive |
| **📦 One block per app** | **🧪 Test mode** | **📱 Feedback right from the app** |
| The tile at the top, everything that belongs to it below – assigned only with evidence, nothing is ever guessed | The app starts in test mode: it shows everything like real deleting and deletes nothing until you switch it off | Sent directly by the PS5 with internet, otherwise via QR code on your phone – no account, no passwords |

<details>
<summary><b>📋 All features in detail</b> (click to expand)</summary>

<br>

**🎮 Controls**

- Control with the DualSense on your TV or in a browser on your phone or PC (home network, no login)
- Dashboard for model, firmware, jailbreak entry points, disc drive pairing and free storage
- Size of every entry shown in the list
- Optionally as an app with its own tile under Media (with ShadowMount+) – just tap the tile: the app brings the ELF with it and starts it by itself, there is only ever one tile
- Uninstall in the app (Options) removes PS5 Cleanup with its tile, app and logs on the console – logs on the USB drive stay
- English, German, Spanish and Portuguese – Square on the start screen switches the language
- Log any time in the Options ("Save log"), also saved as a file by itself when deleting
- As its own source in the Payload Manager: Settings → Manage Sources → Add Source, then `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json` – new versions arrive there by themselves (idea and template: Strongt1me)

**🧹 Clean deleting**

- One pass is enough – before deleting, the loaded background programs are closed; the jailbreak, nanoDNS, Payload Manager and the FTP servers keep running unless exactly they are selected for deletion
- Tiles removed via Sony's uninstall service, screenshots and videos via Sony's delete service, saved data together with its entry in the saved data list
- Every game and file on the M.2 listed individually (folders are kept)
- ShadowMount games: tile only or game + tile, ShadowMount+ is stopped cleanly first
- Playden: single Steam games can be removed on their own – game files, tile and entry in Playden's game list in one pass, Playden itself stays installed. Games that are only left in Playden's list are removed from it. Their saved data is shown with picture and name under saved data, also for games that are already gone. Playden's own data is marked red. Playden has to be closed for this
- At the end: result screen with every entry – if anything is left over, the reason is shown right below it; then restart (recommended) or quit

**🔎 Recognising and assigning**

- One block per app and game (tile at the top, everything belonging to it below, assigned only with evidence – ID, name or the app's own program)
- Readable names and tile images in 7 areas, games (PS5, PS4 and PS3 ISO) with update and each DLC selectable separately
- Unknown homebrew apps: their folders are found from their program files – anything only assumed is never ticked automatically

**🛡️ Safety**

- Jailbreak detection and protection (YouTube/Y2JB, Netflix 'N Hack, Lua games, PS2 save jailbreak, offline WebKit jailbreak)
- Scanning and ticking deletes nothing – nothing is deleted until you confirm (Choose yourself: hold ✕ for 2 seconds, Clean up everything: type `DELETE`)
- Test mode at start: look at everything, delete nothing – switch it off in the Options

</details>

## Requirements

- Jailbroken PS5 with a payload loader or the Payload Manager
- For the ELF: no PC, no FTP and no USB drive needed
- For browser control: a phone or PC in the same home network as the PS5
- Only for the app (optional): ShadowMount+, and copying the app folder to the PS5 once via FTP or a file manager

## How to use

1. **Start – two ways:**
   - **ELF:** load your jailbreak, start `ps5cleanup_v1.5.elf` from the [releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) with your payload loader or Payload Manager.
   - **App (optional):** copy the folder `PSCL00001` from `PS5Cleanup_App_1.5.zip` to `/data/homebrew/` on your PS5. ShadowMount+ adds the tile under Media – after that, just tap the tile. To update, load the newer ELF once – the app brings itself up to date.

   The log goes to a connected USB drive, otherwise onto the PS5 (folder `/data/PS5-Cleanup-Logs`). To use your phone or PC instead, open the address shown at the bottom of the start screen in a browser.
2. *Scan* and look at what was found. The app is in **test mode** and deletes nothing. If the list is right, switch test mode off in the Options.
3. ✕ = *Choose yourself*: tick entries, □ = Continue to delete, hold ✕ for 2 seconds to confirm – or △ = *Clean up everything*: choose the drives, type `DELETE`.
4. At the end the result screen shows every entry, anything left over with the reason. Then ✕ *Restart* (recommended) or ○ *Quit* – the optional feedback comes first. Then start your jailbreak as usual.

**Easier with the Payload Manager:** PS5 Cleanup is available there as its own source – no need to download the ELF and copy it over yourself. In the Payload Manager go to Settings → Manage Sources → Add Source and enter this address:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup then shows up in the list with its icon and can be started right away. New versions are offered by themselves the next time the sources are refreshed. If you get "URL unreachable", name resolution is missing on the PS5, usually because nanoDNS is not running.

**About the app:** copy it via FTP or a file manager. The app brings the ELF with it and starts it by itself through the jailbreak's ELF loader (port 9021). If the loader does not answer, the tile shows “PS5 Cleanup not started” – then load the ELF yourself as usual, the app continues by itself.

> [!WARNING]
> **No "Rebuild Database":** Sony's "Rebuild Database" (Safe Mode) deletes installed **PS4 games from fake PKGs** – they have to be installed again afterwards. With PS5 Cleanup the rebuild is not needed. **Never** choose "Reset PS5" or "Reinstall System Software".

Full guide: [README_EN.txt](docs/README_EN.txt)

<details>
<summary><b>✨ New in 1.5 – Spanish and Portuguese, updates without copying, fixes from your feedback</b> (click to expand)</summary>

<br>

- **New – Spanish and Portuguese** in the ELF, the app and browser control. It starts in your PS5's system language; Square on the start screen or Options → Language switches it. The log stays in English so it can be read for support.
- **New – app update by loading the new ELF:** if it is newer than the installed app, it brings the app up to date – no copying via FTP. After sending feedback, the PS5 shows its number.
- **Improved:** clear console and drive display (model series, paired or not); better order in the list (helper files with their app, data folders named after a game in the game's block, install files in an app's folder with that app); unknown folders on a USB drive are “content unclear”; Payload Manager and other background programs keep running when they are not affected; empty ShadowMount mount folders are tried one by one (feedback #482); pictures and videos: a refused or slow capture no longer stops the rest (feedback #796, #510); if Sony refuses to delete a game there is a second try and the log names the reason (#452, #731); more precise log with path, owner, rights, background programs and timing (feedback #751, #783, #812); clearer texts (feedback #348, #587).
- **Fixed:** add-ons and updates of ShadowMount games no longer show up as leftovers – they go with the game; folders without access rights are released and deleted completely (feedback #454, #669, #692, #710, #714, #718); homebrew apps with private folders and private folders that even their own program may not open no longer stop halfway (feedback #744, #751); the web cache and add-on info of PS4 games go with the game (feedback #587, #268, #312, #541); browser control on a phone held upright fits the screen; Spanish and Portuguese texts no longer get cut off.

[All changes in 1.5](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v1.5)

</details>

Older versions: [all releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

## Compatibility

According to user feedback, PS5 Cleanup runs on PS5, PS5 Slim and PS5 Pro with firmware 4.03 to 13.60. For 7.61 there is only one report so far, and it was negative – if you are on this firmware, scan in test mode first. It is developed and tested on a PS5 Pro (CFI-7021) with firmware 12.00. You can report your console and firmware under [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Troubleshooting

| What happens | What helps |
|---|---|
| The tile shows “PS5 Cleanup not started” | The jailbreak's ELF loader (port 9021) does not answer. Reload the jailbreak or load `ps5cleanup_v1.5.elf` yourself – the app then connects by itself. |
| The Payload Manager says “URL unreachable” | Name resolution is missing on the PS5, usually because nanoDNS is not running. |
| An entry is left over because it is “in use” | A game or program still holds the data, often a suspended game. Restart the PS5 and delete the entry again. |
| Playden games cannot be deleted | Playden has to be closed for this. |
| The browser page does not open | The address is shown at the bottom of PS5 Cleanup's start screen (usually port 9100, otherwise the next free one up to 9109). Your phone or PC has to be in the same home network. |
| Something else did not work | Send feedback with 👎 at the end – the log shows me what happened. Or open an [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## Not touched by the program

System software, disc drive pairing, user account, activation and real licenses, Sony system apps. Nothing is installed or reset. The PS5 app changes Sony's databases only selectively: the entries of deleted saved data, broken add-on information of a game you delete, and tiles that a tool entered directly into Sony's app list and that you select for deletion. Each of these changes is checked first and made completely or not at all.

## Privacy

PS5 Cleanup keeps nothing on the PS5 except its own tile (and the app, if you copy it) and its **logs** (USB drive, otherwise on the PS5) – no settings, no lists, nothing remembered between two starts. “Uninstall” in the app (with the ELF alone, “Remove” at the end of deleting) removes all of it again; logs on the USB drive stay.

<details>
<summary><b>What goes over the network</b> (click to expand)</summary>

<br>

- **Update notice:** at start, PS5 Cleanup asks GitHub (`api.github.com`) once for the latest version. Only this request is sent – as when opening any website, GitHub sees the internet address. Without internet nothing happens.
- **Get update:** only if you choose it in the Options. Then PS5 Cleanup downloads the new version from GitHub and checks size, checksum and that it really is PS5 Cleanup before saving it. It is not run automatically; if anything goes wrong, the old version stays unchanged.
- **Browser control:** the page comes from the PS5 itself and only answers devices in the home network. Nothing goes to the internet; nothing stays in the browser except the tile images in its cache (10 minutes at most). Once PS5 Cleanup has quit, the page is gone too.
- **Feedback:** see [Feedback](#feedback) – nothing goes out without your "Send".

</details>

## Feedback

**Right from the app:** at the end (before "Restart" or "Quit") and in the Options under "Give feedback", PS5 Cleanup briefly asks whether everything worked – optional, "Without feedback" always works. With internet the PS5 sends it directly, without internet it shows a QR code for your phone – no account, no PC.

<details>
<summary><b>What the feedback contains</b> (click to expand)</summary>

<br>

It contains version, edition (app, ELF or browser), system language (only the code), build stamp, model number, firmware, drive pairing, jailbreak entry points, connected storage, ShadowMount, numbers per area, for errors short error codes (step, kind of entry, location, code), your answer and – if you like – a short note. **Never included: accounts, passwords, IP and MAC addresses, serial number.** The key details are shown on the right of the screen under "This will be sent"; nothing goes out until you choose "Send".

**With internet** the PS5 also sends the **cleaned log** (IP, e-mail and MAC addresses, serial numbers and the user ID removed). It contains names of games and apps and folder paths of your console – so that an error can be traced. **Without internet** the QR code only holds the details and numbers, no log; nothing is stored until you tap "Send" on your phone. As with any website visit, the server briefly sees the internet address – it is not stored. The page runs on Cloudflare at `feedback.ps5cleanup.workers.dev` ([privacy notice](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en)).

</details>

More detail: via [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues), [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (model, firmware and result under [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) or on psxtools.de – ideally with the **log**. This also works without deleting anything: in the Options, "Save log" saves it to the USB drive – in test mode too.

<a name="community-en"></a>
### 🗳️ PS5 Cleanup Community – Your Feedback Matters!

**Which PS5 do you own?** Help me improve PS5 Cleanup across different console models and firmware versions!

[**🗳️ Vote in the poll**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Join discussions**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Report compatibility**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## License and thanks

The PS5 app (`1.5/`, `ps5cleanup_v1.5.elf`, `PS5Cleanup_App_1.5.zip`) is GPL-3.0-or-later (c) 2026 da_Chris86; the code of the former Windows version is MIT – license text: [LICENSE](LICENSE), third-party components: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

Thanks to [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), the makers of ShadowMountPlus and PS5Upload and [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (QR code library).

Thanks to everyone who helps with logs and feedback – and for your trust in PS5 Cleanup.

Developed by da_Chris86 with Claude (Anthropic). Independent code review: OpenAI Codex. Idea, requirements and real-console testing by da_Chris86.

**Use at your own risk – deleted data is gone for good.** Back up saved data, pictures, videos and anything else important to you first. Unofficial community project, not affiliated with Sony. PlayStation and PS5 are trademarks of Sony Interactive Entertainment Inc.
