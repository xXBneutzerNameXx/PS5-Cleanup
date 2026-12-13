<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Clean up your PS5, no reinstall, no reset">

🇬🇧 **English** · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 [Italiano](README.it.md)

**Clean up your PS5 like freshly set up – no reinstall, no reset.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2013.60-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![License](https://img.shields.io/badge/License-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Download PS5 Cleanup 1.8](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>One file is enough: <code>ps5cleanup_v1.8.elf</code>. Optional: the app with its own tile, <code>PS5Cleanup_App_1.8.zip</code>.</sub>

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

<sub>The app runs in English, German, Spanish, Portuguese, French and Italian – switch the language on the start screen.</sub>

</details>

## What is it?

**PS5 Cleanup** brings a jailbroken PS5 back to a freshly-set-up state – without reinstalling or resetting the system software. It runs **directly on the PS5** (`ps5cleanup_v1.8.elf`, own home-screen tile – optionally as an app, no PC and no Homebrew Launcher needed, DualSense on your TV – or in a browser on your phone or PC), lists everything with readable names and deletes only what you select – single games, saved data and trophies, or everything at once. Available in **English, German, Spanish, Portuguese, French and Italian** (starts in your PS5's system language if it is one of these, otherwise in English; Square on the start screen switches the language).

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
- English, German, Spanish, Portuguese, French and Italian – Square on the start screen switches the language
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

- Jailbreak detection and protection (YouTube/Y2JB, Netflix 'N Hack, Lua games, PS2 save jailbreak, PS5 LiteJB, offline WebKit jailbreak)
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
   - **ELF:** load your jailbreak, start `ps5cleanup_v1.8.elf` from the [releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) with your payload loader or Payload Manager.
   - **App (optional):** copy the folder `PSCL00001` from `PS5Cleanup_App_1.8.zip` to `/data/homebrew/` on your PS5. ShadowMount+ adds the tile under Media – after that, just tap the tile. To update, load the newer ELF once from the top folder of a USB stick or through the Payload Manager – the app brings itself up to date.

   The log goes to a connected USB drive, otherwise onto the PS5 (folder `/data/PS5-Cleanup-Logs`). To use your phone or PC instead, open the address shown at the bottom of the start screen in a browser.
2. *Scan* and look at what was found. The app is in **test mode** and deletes nothing. If the list is right, switch test mode off in the Options.
3. ✕ = *Choose yourself*: tick entries, □ = Continue to delete, hold ✕ for 2 seconds to confirm – or △ = *Clean up everything*: choose the drives, type `DELETE`.
4. At the end the result screen shows every entry, anything left over with the reason. Then ✕ *Restart* (recommended) or ○ *Quit* – the optional feedback comes first. Then start your jailbreak as usual.

**Easier with the Payload Manager:** PS5 Cleanup is available there as its own source – no need to download the ELF and copy it over yourself. In the Payload Manager go to Settings → Manage Sources → Add Source and enter this address:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup then shows up in the list with its icon and can be started right away. New versions are offered by themselves the next time the sources are refreshed. If you get "URL unreachable", name resolution is missing on the PS5, usually because nanoDNS is not running.

**About the app:** copy it via FTP or a file manager. The app brings the ELF with it and starts it by itself through the jailbreak's ELF loader (port 9021). If the loader does not answer, the tile shows “PS5 Cleanup not started” – then load the ELF yourself as usual, the app continues by itself.

> [!WARNING]
> **No "Rebuild Database":** Sony's "Rebuild Database" (Safe Mode) deletes games you installed yourself from **PKG files (PS4 and PS5)** – they have to be installed again afterwards. With PS5 Cleanup the rebuild is not needed. **Never** choose "Reset PS5" or "Reinstall System Software".
>
> **Best result:** restart the PS5, load only your jailbreak and start PS5 Cleanup – without ShadowMount, Kraken Mount or other payloads from your autoloader. If ShadowMount doesn't stop in time, everything that concerns ShadowMount stays untouched for safety – that is not an error, just restart and delete again.

Full guide: [README_EN.txt](docs/README_EN.txt)

<details>
<summary><b>✨ New in 1.8 – stuck old games cleaned up, running games closed first, backports go with their game</b> (click to expand)</summary>

<br>

- **New:** a game or app that is still open is closed before it is deleted; a downloaded system update is detected (PS5 Cleanup warns and names Sony's own way to delete it); nameless leftovers get their name from the official game list or the ProsperoStore and JobeesLair catalogs; the box “New in …” comes up to date from the server; program files an app places elsewhere appear with that app.
- **Improved:** the browser looks the same as the TV; old leftovers say since when they have been lying there; nexHEN and HyperHEN keep running while deleting; the autoloader start list is listed under Other; if ShadowMount doesn't stop in time, the end says clearly that this is not an error and what to do (#1468); with ps4mount, the log says step by step what to do when PS5 Cleanup runs as an app (#1637); reading programs stops after 60 seconds on slow storage (#1391); the reason for anything left over is shown in full at the entry; klogsrv keeps running while deleting.
- **Fixed:** hard crash of the PS5 when the ELF was left, brought back and left again (since 1.1); old games that were also noted as a purchase at another game got stuck (#1443); a backport stayed behind after its game was deleted – now it goes with its game; folders with leftover update files counted as a game; tool and collection folders were sometimes assigned to a game (#1363, #1372); with an empty game folder left by Sony, PS5 Cleanup no longer waits 5 minutes per game (#1498, #1277); PS4 and PS5 games whose ID was also in Sony's add-on table stayed – now the tile is removed (#1585, #1670); a tile stayed with “the game is running” although the game was closed (#1736); a store stayed with “Device busy” when PS5 Cleanup ran as an app (#1630, #1647, #1368).

[All changes in 1.8](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v1.8)

</details>

Older versions: [all releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

## Compatibility

According to user feedback, PS5 Cleanup runs on PS5, PS5 Slim and PS5 Pro with firmware 4.03 to 13.60. It is developed and tested on a PS5 Pro (CFI-7021) with firmware 12.00 and on a second PS5 Pro (CFI-7121) with firmware 13.60. You can report your console and firmware under [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Troubleshooting

| What happens | What helps |
|---|---|
| The tile shows “PS5 Cleanup not started” | The jailbreak's ELF loader (port 9021) does not answer. Reload the jailbreak or load `ps5cleanup_v1.8.elf` yourself – the app then connects by itself. |
| The Payload Manager says “URL unreachable” | Name resolution is missing on the PS5, usually because nanoDNS is not running. |
| An entry is left over because it is “in use” | A game or program still holds the data, often a suspended game. Restart the PS5 and delete the entry again. |
| Playden games cannot be deleted | Playden has to be closed for this. |
| The browser page does not open | The address is shown at the bottom of PS5 Cleanup's start screen (usually port 9100, otherwise the next free one up to 9109). Your phone or PC has to be in the same home network. |
| Some entries stay “to be safe because ShadowMount was still active” | ShadowMount did not stop in time – that is not an error. Restart the PS5, don't load ShadowMount (or Kraken Mount), delete again. |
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

**With internet** the PS5 also sends the **cleaned log** (IP, e-mail and MAC addresses, serial numbers and the user ID removed). It contains names of games and apps and folder paths of your console – so that an error can be traced. **Without internet** the QR code only holds the details and numbers, no log; nothing is stored until you tap "Send" on your phone. As with any website visit, the server briefly sees the internet address – it is not stored. The page runs on Cloudflare at `feedback.ps5cleanup.workers.dev` ([privacy notice](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en)). On request your feedback is deleted: open an issue on [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) and mention its number, shown after sending (or roughly the time and model).

</details>

More detail: via [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues), [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (model, firmware and result under [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) or on psxtools.de – ideally with the **log**. This also works without deleting anything: in the Options, "Save log" saves it to the USB drive – in test mode too.

<a name="community-en"></a>
### 🗳️ PS5 Cleanup Community – Your Feedback Matters!

**Which PS5 do you own?** Help me improve PS5 Cleanup across different console models and firmware versions!

[**🗳️ Vote in the poll**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Join discussions**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Report compatibility**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## License and thanks

The PS5 app (`1.8/`, `ps5cleanup_v1.8.elf`, `PS5Cleanup_App_1.8.zip`) is GPL-3.0-or-later (c) 2026 da_Chris86; the code of the former Windows version is MIT – license text: [LICENSE](LICENSE), third-party components: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

Thanks to [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), the makers of ShadowMountPlus and PS5Upload and [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (QR code library).

Thanks to everyone who helps with logs and feedback – and for your trust in PS5 Cleanup.

Developed by da_Chris86 with Claude (Anthropic). Independent code review: Claude Code. Idea, requirements and real-console testing by da_Chris86.

**Use at your own risk – deleted data is gone for good.** Back up saved data, pictures, videos and anything else important to you first. Unofficial community project, not affiliated with Sony. PlayStation and PS5 are trademarks of Sony Interactive Entertainment Inc.
