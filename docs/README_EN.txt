PS5 CLEANUP 2.1 by da_Chris86
=============================

Brings a jailbroken PS5 back to a freshly-set-up state - without
reinstalling and without a reset. The program never touches your account,
licenses, system software or the disc drive pairing. For all PS5 models
(PS5, Slim, Pro, each with disc drive or as Digital Edition).

WHICH FILE IS WHICH? - PLEASE READ FIRST!
-----------------------------------------
  ps5cleanup_v2.1.elf ...... the PS5 app. It starts in TEST MODE ("TEST
                            MODE" at the top): it shows everything and
                            deletes nothing. It only deletes once you
                            switch test mode off in the Options AND
                            explicitly confirm the deletion.
  PS5Cleanup_App_2.1.zip ... OPTIONAL, separate download: PS5 Cleanup as
                            an app with its own tile under Media (needs
                            ShadowMount+). The app brings the ELF with
                            it: just tap the tile, it starts PS5 Cleanup
                            by itself. See "AS AN APP" below.
                            Without the app everything works as before.
  Not sure, other model or other firmware? Leave test mode on and first
  take your time to look at what is offered.

IMPORTANT: NO "REBUILD DATABASE"
--------------------------------
- Sony's "Rebuild Database" (Safe Mode) deletes games you installed
  yourself from PKG files (PS4 and PS5) - they have to be installed again
  afterwards. With PS5 Cleanup the rebuild is not needed.
- NEVER choose "Reset PS5" or "Reinstall System Software".
- Best result: restart the PS5, load your jailbreak and start PS5 Cleanup.
  PS5 Cleanup closes running programs itself before deleting. If
  ShadowMount doesn't stop in time, everything that concerns ShadowMount
  stays untouched for safety. That is not an error - just restart and
  delete again.

TWO WAYS
  - Choose yourself: tick single entries. If one game or tool causes
    problems, delete only its data, saved data or trophies. Everything
    else stays. Nothing is ticked beforehand.
  - Clean up everything: everything on the internal SSD at once, like
    freshly set up - including leftovers whose owner is not certain and
    backup copies made by tools. If you want to keep any of them, use
    "Choose yourself". System software, drive pairing, account and real
    licenses are never touched, and the Jailbreak section always stays.
    You can add the M.2; extended storage and USB drives are never
    included. Beforehand it shows
    exactly how many games and entries are deleted on each drive and how
    much space is free afterwards. Tiles whose game stays on another drive
    are counted separately.

TESTED: 2.1 on two PS5 Pro (CFI-7121) with firmware 13.60 and 14.42, 2.0
also with 12.00 and 14.23. According to your feedback, PS5 Cleanup runs
from firmware 4.03 on. Firmware 14.xx needs kstuff, and the app also needs
ShadowMount+. Firmware newer than 14.42 hasn't been tested yet: there PS5
Cleanup only looks and backs up - deleting, restoring and uninstalling
will come with an update.

FEEDBACK
  At the end PS5 Cleanup briefly asks whether everything worked - it is
  optional, "Without feedback" always works. If the PS5 is connected to
  the internet, it sends the feedback directly. Without internet it shows
  a QR code: scan it with your phone, tap "Worked" or "Did not work",
  done - no account and no PC needed. What is sent is shown on the right
  of that screen under "This will be sent" and here in DETAILS under
  "Feedback". For more detail use GitHub (issues or discussions) -
  ideally with model, firmware and the log (see "Log"
  under DETAILS). This also works without deleting anything.


HOW TO USE (PS5 app, directly on the PS5)
-----------------------------------------
1. Load your jailbreak and start ps5cleanup_v2.1.elf with your payload
   loader or Payload Manager. No USB drive needed - if one is plugged in,
   the log is saved there.
   In the Payload Manager it also works as its own source: Settings ->
   Manage Sources -> Add Source, then enter:
   https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json
2. On first start the "PS5 Cleanup" tile appears. The start screen shows
   console, disc drive pairing and jailbreak at a glance.
3. Cross = "Scan". Afterwards you see three tabs with their sizes: Games,
   Media and More. Test mode is on, nothing is deleted. If everything is
   right, switch test mode off in the Options.
4. Cross = "Choose yourself": every game and every app is a tile. Cross
   opens it and shows everything that belongs to it. Tick what should go,
   then Square = "Continue to delete". The confirmation screen shows on
   the left what will be deleted, on the right what stays in any case. To
   delete, hold Cross for 2 seconds (releasing cancels).
   Or Triangle = "Clean up everything": add the M.2 with Cross,
   type DELETE with Triangle, then Triangle = "Clean up".
5. At the end the result screen shows every entry. If everything is gone:
   Cross = "Restart" (recommended) or Circle = "Quit". If anything is left
   over, the reason is shown right below it; then Cross = "Try again"
   (scans again and ticks what is left), Triangle = "Report a problem" or
   Circle = "Quit". The optional feedback comes before quitting or
   restarting. After the restart, start your jailbreak as usual. Do not
   rebuild the database (see above).

BUTTONS
  Cross ............ open a tile, tick, confirm
  Circle ........... back; on the start screen hold = quit
  Triangle ......... "Clean up everything"; in the overview: all on/off;
                     in an opened tile: select all of it
  Square ........... language (start screen); in the selection: "Continue
                     to delete"
  L1 / R1 .......... change tab (Games, Media, More); on the start screen
                     after scanning R1 = "Scan again"
  L2 / R2 .......... one page further
  Right / Left ..... in an opened tile: expand and collapse a row
  Touchpad ......... "Back up & restore" (Backup), from almost any screen
                     (not while scanning/deleting and not on the result
                     screen)
  Options .......... options; while scanning and deleting: log
  The button bar at the bottom always shows what works on that screen.

CONTROL IN A BROWSER (on your phone or PC)
  Everything also works in a browser - with mouse, keyboard or finger. The
  address is at the bottom right of the start screen (usually port 9100;
  if it is taken, the next free one up to 9109) and in the Options under
  "Browser control" also as a QR code. Phone or PC must be in the same
  home network as the PS5. No login, nothing to install. The page shows
  the same as the TV: the same steps, the same test mode. Only confirming
  a deletion is different: instead of holding Cross for 2 seconds, you
  tick "I have checked what will be deleted" and then click "Delete now".
  For "Clean up everything", type DELETE. What you tick in the browser is
  shown on the TV too. When PS5 Cleanup quits, the page is gone too.

AS AN APP (optional, with ShadowMount+)
  1. Copy the folder PSCL00001 from PS5Cleanup_App_2.1.zip to
     /data/homebrew/ on your PS5 (FTP or file manager).
  2. ShadowMount+ adds the tile "PS5 Cleanup" under Media.
     ShadowMount+ must be running for this - if you deleted ShadowMount
     tiles with PS5 Cleanup, load ShadowMount+ again or restart the PS5.
  3. Tap the tile - done. The app brings PS5 Cleanup (the ELF) with it
     and starts it by itself through the jailbreak's ELF loader (port
     9021). You no longer need to load an ELF yourself. If PS5 Cleanup is
     already running, the app connects to it directly.
  New version: load the newer ELF once from the top folder of a USB
  stick or through the Payload Manager - the app brings itself up to
  date (app files and the ELF inside it), no copying needed. If the app
  is open at that moment, the update follows once you close it. If the
  ELF is only sent over the network to the ELF loader, the ELF inside
  the app stays old - the app then tells you what to do.
  If the ELF loader does not answer, the tile shows "PS5 Cleanup not
  started". Then load ps5cleanup_v2.1.elf yourself as usual - the app
  continues by itself. If the console shows "CE-107750-0" when you tap
  the tile, the launch permission is missing: set the permissions of the
  folder PSCL00001 and everything in it to 777 in your FTP program - or
  load the ELF once, it sets them itself.
  Bottom right shows whether you are in the app or the ELF.
  With the app installed, an ELF loaded by hand only runs in the
  background - you use it through the app. To use only the ELF again:
  choose "Uninstall PS5 Cleanup" in the app.

UNINSTALL
  With the app: Options, "Uninstall PS5 Cleanup". With the ELF alone:
  choose "Remove" at the end of a deletion. Both remove PS5 Cleanup itself
  - program, tile, start folder, the app with the ELF inside it, its own
  data and the logs on the internal storage and the M.2. Your games and
  data stay as they are. Your backups stay too, and so do logs on a USB
  drive. If something cannot be removed, PS5 Cleanup stays startable and
  keeps its logs, so you can see what happened.

UPDATES
  At start PS5 Cleanup checks whether there is a new version. If so, the
  top shows "New version ..." and the Options show "Get update"
  (Triangle). The new version is downloaded and checked (size, checksum,
  that it really is PS5 Cleanup) and goes where PS5 Cleanup is now.
  "Yes, replace" (recommended) deletes the old file only after the new
  one is fully checked; "No, keep both" puts it next to it. If anything
  goes wrong, the old version stays unchanged. Afterwards "Start the new
  version" starts the new version right away - the old one quits. Only
  the file just checked is started. This button exists from 1.6 on; when
  updating from 1.5 to 1.6, quit PS5 Cleanup and start the new file
  yourself.
  Updating from 1.2: the updater in 1.2 may put the new file next to the
  old one instead of replacing it. In that case simply delete the old file
  ps5cleanup_v1.2.elf yourself. From 1.3 on, the update replaces it
  properly.


BACKUP & RESTORE
----------------
  The touchpad ("Backup" in the button bar, the "Backup" button in the
  browser) opens "Back up & restore" from almost any screen. Not while
  scanning or deleting and not on the result screen - there you only get a
  short notice. On a question before deleting (confirmation, typing
  DELETE) the touchpad cancels the question; your selection stays. The
  page looks like the clean-up list: sections, tile images, checkboxes.
  - Back up: saves, trophies, pictures and videos, apps and homebrew with
    their data and settings - to the USB drive or the M.2 SSD, in the
    folder PS5-Cleanup-Sicherung, separately for each console. Games are
    not backed up, the jailbreak entry only if you tick it yourself.
    Without a USB drive and without an M.2 there is no target - then you
    only get a notice (extended storage is not a target). Nothing is
    ticked beforehand, you tick yourself; what is already backed up is
    not copied again.
  - Restore (second tab, Touchpad): tick what should come back. What is
    missing on the PS5 is added. What is different there is replaced with
    the state from the backup - if it is newer on the PS5, PS5 Cleanup
    asks first. Trophies you tick come back, even if the PS5 already has
    some for that game. If you restore more later, what you restored
    before stays. After "Clean up everything" the page opens right on
    Restore.
  - Test mode: backing up also works in test mode (it only copies,
    everything on the PS5 stays). Restoring only works once test mode is
    off - if you press Triangle on the Restore tab, the app tells you that
    test mode is on and that you have to switch it off with the Options
    button to restore.
  - If a backup did not finish (cancelled, rest mode, restart), PS5
    Cleanup says so the next time - then simply back up again.
  - Savegames keep two versions in the backup. With the right arrow
    button you restore the previous one instead of the newest.
  - "Delete backup" deletes this PS5's backup completely - on the USB
    drive and the M.2 -, only after asking.


NEW IN 2.1
----------
Bug fixes only, no new features.

Fixed
- Games from your library: if you had already uninstalled a game you own,
  it was sometimes still listed as a game and its leftovers could not be
  deleted. Now only the leftovers go. The game stays in your library.
- Tiles without a game: if the PS5 refuses to remove them, PS5 Cleanup can
  now also remove the tiles of PS5 games you own.
- Correct names: saves and leftovers of deleted games are now named as in
  your library, no longer "RebelSettings", for example.
- Large USB drives: folders with many thousands of files are scanned
  faster. With a large backup on the drive, sizes are now counted in
  seconds instead of minutes.
- PS4 trophies: backing up, deleting and restoring now also work when the
  PS5's counters don't match its own list. What you tick comes back, even
  if the PS5 already has trophies for that game. This works in any order,
  also mixed with PS5 trophies and after you deleted all of them. The
  overview of your PS4 trophies is no longer an item of its own in the
  list: PS5 Cleanup keeps it matching when you delete and restore. If it
  is already damaged, PS5 Cleanup asks after the scan whether it should
  repair it. The trophies themselves are not changed.
- Leftovers stayed if Sony's database contained unused space. Now they go.
- Large backups with well over a thousand pictures and videos stopped
  halfway because memory was full. Now they run through.
- Videos were left behind although the PS5 had accepted the deletion. PS5
  Cleanup now deletes such videos itself afterwards.
- Tiles and apps stayed if the PS5 answered slowly once, if Sony's
  database mentioned the game in one more place or if the app folder was
  already gone. Now they go.
- The "_tmp_sdmemory" folder next to your saved data could not be deleted.
  Now it goes as long as no game and no other app is open.
- Games via ps4mount: PS5 Cleanup now waits long enough for ps4mount to
  close. While PS5 Cleanup was open as an app, ps4mount could never be
  closed and the games stayed. This now works.
- Sony's service busy: while another program is registering games, for
  example Kraken Mount, the PS5 does not answer for about 20 seconds. PS5
  Cleanup now waits instead of giving up.
- Hidden games: PS4Mount and Home Screen Manager sometimes hide your
  installed games for a few seconds. PS5 Cleanup now waits until they are
  back and deletes nothing in the meantime.
- Kraken Mount: When you delete it, its small note files about your
  installed games are now deleted too. Until now they stayed and could
  only be deleted together with the game.
- Less is left behind: If a single file cannot be deleted, only that file
  and the folders it is in stay. Everything else is deleted. If you ticked
  games on extended storage, M.2 or USB, they are now also deleted while
  another program has games mounted. "Clean up everything" still leaves
  the M.2 alone unless you explicitly include it. Background programs get
  more time to close.
- Playden: Games from GOG, Epic and EA as well as imported games can now
  be deleted just like Steam games. If Playden does not answer right away,
  PS5 Cleanup asks again instead of giving up.
- Very many entries: PS5 Cleanup now needs much less memory - even if the
  "Delete permanently?" page stays open for a long time.
- Backing up pictures and videos: if the account a capture belongs to
  can't be determined, it now counts as not backed up. Until now it said
  "backed up", but it could not be restored.
- Comparison after deleting: deleted captures are now counted. It no
  longer says "only partly possible" when the last app's empty folder goes
  too.
- After restoring an app, its data no longer says "no longer on the
  console".

Clearer
- "Clean up everything" now says right on the button that your games are
  deleted too.
- Your own games and saves: if a folder contains saves or games that only
  you have, it now says "gone for good", for example with RPCS3,
  ProsperoEden or in Playden's import folder. Until now it sometimes said
  "set up again" or "download again". Such folders are now only deleted if
  you tick them individually or clean up everything, and the final
  question before deleting names them.
- Deliberately left alone: if something on the PS5 differs from what PS5
  Cleanup knows, it stays untouched. This is now stated clearly and no
  longer sounds like an error.
- Game still open or ShadowMount still active: such entries are now listed
  as "unchanged", no longer as "error".
- Low memory: if PS5 Cleanup stops a backup or restore because of it, it
  now says why and what helps. If memory runs out while deleting, Sony's
  database is never left half-changed.
- Translations: misleading wording has been improved in eight languages.
- Log: it gives the reason for every refusal. That helps me find errors
  faster. It also shows right after the scan what could cause trouble
  later. If you answer "No" in the feedback, the list of everything PS5
  Cleanup found is now sent along.


NEW IN 2.0
----------
- Firmware 14.00 to 14.42: PS5 Cleanup now scans, deletes, backs up and
  restores there - as the ELF, as the app and in the browser. It needs
  kstuff; the app also needs ShadowMount+.
- Tiles instead of a long list: everything is in three tabs - Games, Media
  and More. Each tile shows picture, name and size. Open it and you see
  what belongs to it on one page: the game with updates and add-ons,
  installation files, data, pictures and videos. Saves and trophies have
  their own tiles under More.
- Smooth and sharp in 4K: the app now draws with the PS5's graphics chip.
  The background shows the picture of the game you have highlighted.
- Pictures and videos one by one: look at each capture with its preview
  and select it on its own, separated into your own captures and trophy
  captures - HDR captures too.
- Backups at a glance: with PS5 Cleanup installed as an app, its tile
  shows which console and which account each backup comes from, when it
  was made and how big it is. Cross goes straight to restoring.
- Restoring made easier: you no longer have to start a game or earn a
  trophy before saves and trophies come back. PS5 Cleanup creates what is
  missing itself. Only the account must still be on the PS5.
- Open games: if you want to delete or restore saves or trophies of a game
  that is still open, PS5 Cleanup tells you first and closes it itself.

Firmware 14.xx
- Starting on 14.00 to 14.42: the ELF shows its own picture on the TV
  there too. If the app is installed and kstuff and ShadowMount+ are
  running, it opens the app instead.
- Without kstuff you get a clear message saying what is missing. You can
  still use PS5 Cleanup in the browser.
- Waiting after kstuff: on 14.xx, PS5 Cleanup waits up to 55 s if kstuff
  has only just been loaded. Otherwise the console can crash.
- ElNino is recognized as the jailbreak and named in the status bar.
- Firmware newer than 14.42 hasn't been tested yet. There PS5 Cleanup only
  looks and backs up; deleting and restoring will come with an update.
- PS4 trophies on 14.40 and 14.42: deleting, backing up and restoring
  works there too (tested on 14.42). Sony's trophy overview keeps loading.

The new interface
- The same everywhere: TV, app and browser show the same tiles. In the
  browser, one click now changes the order.
- Tiles: long names take up to three lines, so you recognize every game
  right away. If that isn't enough, the name scrolls in the highlighted
  tile.
- Opened tile: what belongs together is one row that opens with → and
  closes with ← - all add-ons or all installation files of a game, for
  example.
- Info card: on the left you see what the highlighted row contains and
  what happens after deleting it, plus folders, origin (ShadowMount,
  Store, disc or fPKG), title ID and account.
- Status bar: model, firmware, all drives with their free space, the drive
  pairing and the jailbreak are always visible.
- Programs without a tile of their own are listed one by one under Media,
  with the picture from the program itself. Programs on the USB stick are
  together in one tile.
- Payload Manager: what it downloaded is in its tile. What you uploaded
  yourself is a separate row, and PS5 Cleanup asks again before deleting
  it.
- Copies of Sony's app database that a program such as ps5-db-restore has
  put into its folder are listed separately with their date. They don't
  disappear by accident together with another program.
- Correct names: saves of PS5 games that are no longer installed now carry
  the name of their game. Until now there was sometimes only the title ID
  or even the name of another game.
- Several trophy lists: if a game has more than one, such as DRIVECLUB and
  DRIVECLUB BIKES, each one shows its own picture.
- PS4 and PS5 version: if you have both versions of a game, they are
  labelled - also for their pictures and videos.
- Installation files: PS5 Cleanup reads from the PKG file whether it is
  the game, an update or an add-on, and shows it in the right place.
- Leftovers belong to their game: empty game folders, notes on cloud sync,
  sharing settings and info on games on USB drives used to be loose under
  "Other". Now you find them with their game. If nothing else of a game is
  left, its leftovers are under "Other" in one row.
- Progress while scanning: percentage and remaining time follow the actual
  time instead of jumping. Each drive now shows its own progress, and a
  counter shows how many sizes have been counted.

Backup & Restore
- Missing folders: if the folders for saves or trophies are missing on the
  PS5, PS5 Cleanup now creates them. Until now you had to start the game
  once first. Your own folders on the M.2 SSD are backed up, but, as in
  1.9, not offered for restoring. If you need them, copy them back from
  the drive yourself.
- All or nothing: a save, a trophy set or a capture comes back completely,
  or everything stays as it was. Even if you cancel halfway, nothing is
  left half done.
- See what you restore: captures that are no longer on the PS5 show their
  preview from the backup. Games and trophy lists get their picture from
  there too.
- The right account: captures come back to the account they belong to. If
  the account of a backup isn't on the console, nothing of that account is
  restored, and the page says so. If you do reinstall a PS5: make Sony's
  own backup as well and restore that one first. Without it the console
  gives your account a new internal number, and PS5 Cleanup 2.0 can't
  restore the data of that account.
- Name and account ID in the backup: each account is now stored with its
  name and account ID, also in the form Remote Play needs. After setting
  up the console again you still know which one belonged to which account.
  PS5 Cleanup only reads the account ID and never changes it.
- Note about a backup: if exactly this state has been backed up, it says
  when deleting that you can restore it.
- Backups made with 1.9 keep working. For pictures and videos, every
  account in the backup must still be on the PS5. If the backup has no
  saves or trophies, its pictures and videos don't come back - back them
  up again with 2.0.

Privacy
- Logs: the internal number of your account and the ID of your console are
  no longer in the log file. Name and account ID were never in it.
- Name and account ID: they are only on your screen and in your backup.
  Whoever has your drive can read them there.

Improved
- Faster scan: several drives are read at the same time, and most program
  files only once.
- App closed via the PS menu: PS5 Cleanup then ends properly and starts
  from the beginning next time instead of continuing where it left off.
- Sizes are now also shown for locked rows.
- Feedback can now also be sent after backing up and restoring.
- Running installations are left untouched.
- New apps recognized, for example Prospero Horizon, PartyLink and
  BuzzCast. With Prospero Horizon, the Minecraft worlds of the main
  profile are listed one by one.
- Always free: the options now show the address of this page. PS5 Cleanup
  is always free of charge here. If you paid for it somewhere, you didn't
  have to.

Fixed
- One unreadable folder used to hold up everything else. Now only that
  folder stays, and the rest is deleted (#3005).
- Open game and trophies: trophies could be deleted while the game was
  still open, and the save stayed. Now the game is closed first.
- Dead tile stayed because other titles had the same package info (#2910).
- Hidden games: if you had hidden a game in the library, a dead tile
  stayed after deleting. Now it is removed.
- Running ShadowMount game: PS5 Cleanup now closes it before it stops
  ShadowMount. If the game stays mounted anyway, the result page names the
  real reason (#3200).
- The app didn't open without kstuff, and nothing said why. Now PS5
  Cleanup points it out beforehand (#3122).
- "Scan again" still showed the percentage from last time for a moment.
- Singular and plural for pictures and videos are now correct in all
  languages (#2859).
- Memory: scanning several times in a row used more memory each time. That
  is over.


NEW IN 1.9
----------
New
- Backup & Restore: back up saves, trophies, pictures and videos, apps
  and homebrew to the USB drive or the M.2 and restore them selectively -
  also after "Clean up everything". See BACKUP & RESTORE.
- More precise assignment: many files and folders that used to be under
  "Other" now belong to their program - recognized from the program
  files themselves and from user feedback.
- "Clean up everything" only offers the M.2 as an extra drive; extended
  storage and USB drives always stay untouched.
- Store image cache and info on games on USB drives: ticking them one by
  one shows a warning that tile images may be missing afterwards without
  PSN.
- Arabic, Russian, Polish, Turkish: the texts on the TV, in the app and in
  the browser; the log stays in English. The font now includes Cyrillic;
  Arabic letters are joined and set right to left.
- Collection folders split up: folders like games, saves, roms or backups
  inside a program's data folder are split into their items. What clearly
  belongs to exactly one item, such as its cloud copy, goes with it.
  Anything that could belong to more than one item, and collection folders
  with links or very many items, stay with the program, to be safe.
- New category icons on the overview.
- PS5NAS (/data/ps5share) belongs to its tile; the line names the password
  vault.
Improved
- Faster scan: with a USB drive connected, PS5 Cleanup keeps a note list
  of the program files it has already read and only reads changed ones
  again; sizes are counted with several threads. The overview appears
  once the sizes are counted (at most 30 s - the rest is counted in the
  background).
- Backup & Restore without a target: without a USB drive and without an
  M.2 the touchpad shows a notice instead of an empty page. Extended
  storage is not a backup target.
- Games on extended storage: their tile info on the internal SSD now
  appears in the block of the game.
- Pictures and videos without the app: Sony's service deletes them only
  inside an app. If PS5 Cleanup runs only in the background (app closed,
  operated from the browser), the entry now says exactly that - and
  the result page says how: open PS5 Cleanup from its tile and delete
  once more.
- Save of a running game: a save cannot be deleted while its game is open
  (even in the background). The result page now says so instead of
  asking for the log.
- Result page: rows with pictures and videos are shown like in the list
  (game and part).
- News box "New in …": comes only from the server, so it never shows an
  old version.
- Log after rest mode: if the USB drive was briefly gone while waking up,
  the log file is opened again and continues.
- Headings in all languages are written in capitals correctly (Polish,
  Turkish, Russian), and sizes under 1 KB are translated.
- "PS5 Cleanup" is never split across two lines.
Fixed
- Hanging USB stick: a program file on a slow or faulty USB stick could
  block the scan for minutes (#2031, #2162). It now counts as not
  readable after 20 s.
- Rest mode during the scan: everything on the USB drive could show 0
  bytes afterwards. PS5 Cleanup now waits up to 30 s for the drive after
  waking up and scans again; if it does not come back, the log says so.
- Backup: if Sony's list for an entry could not be read, the entry still
  counted as backed up. It is now reported as not backed up.
- "The keyboard could not be opened" when pressing Triangle in the browser
  at "Clean up everything" before DELETE was typed correctly. Now it just
  asks you to type the word.
- A program folder with a backup folder inside warned about backups at its
  settings entry, although the backups were already their own entry.
- Browser and TV: when a name needs three lines, the text below it starts
  lower instead of touching it.

NEW IN 1.8
----------
New
- Running games and apps are closed first: if a game or app you want to
  delete is still open, PS5 Cleanup closes it before deleting. PS5
  Cleanup itself stays open.
- Programs and data assigned more precisely: program files an app places
  outside its own folder now appear in that app's block - such as the
  engine of PS5 Backup Center or the helper of Roblox. This is
  recognized from the program file itself, for every app, without a
  fixed list.
- Downloaded system update: if a system update is waiting but not
  installed yet, PS5 Cleanup shows a warning and names Sony's own way to
  delete it (Notifications > OPTIONS > Delete). PS5 Cleanup itself
  deletes nothing in the update folder.
- Names for nameless leftovers: if no name is left on the console, PS5
  Cleanup uses the official game name or the name from the homebrew
  catalogs ProsperoStore and JobeesLair. The list is built in and
  refreshed once a day while the PS5 is online. No data is sent along.
- News in the app: the box "New in …" on the start page and in the
  update window now comes up to date from the server. Without internet,
  the built-in text stays.

Improved
- Browser like TV: start page, questions, windows and texts in the
  browser now look the same as on the TV, in all six languages.
- Old leftovers with a date: leftovers of a game that was deleted
  outside Sony earlier now say since when they have been lying there.
- nexHEN and HyperHEN keep running while deleting, like etaHEN and
  onionHEN already did. Until now they were closed every time, even when
  they were not selected.
- Autoloader start list: the folder ps5_autoloader is listed under Other
  and no longer at a jailbreak it doesn't belong to.
- Waiting line while scanning: with very many folders it shows up less
  often and says how far the scan is.
- Clearer result: if something stays, the reason is now shown in full at
  the entry, on up to four lines. Red warnings always stay visible.
- klogsrv keeps running while deleting, like the FTP server and Payload
  Manager, so a kernel log capture no longer stops.
- When ShadowMount doesn't stop in time: the result page says clearly
  that this is not an error, and what to do - instead of "could not be
  fully removed" and a request for the log (#1468).
- ps4mount as app: if PS5 Cleanup runs as an app, ps4mount refuses to
  stop (it takes the app for an open game). The log now says how to do
  it: close PS5 Cleanup, stop ps4mount on its web page (tile PS4Mount or
  browser, port 8770) with "Stop (before rest mode)", open PS5 Cleanup
  and delete again (#1637).
- Reading programs on slow storage stops after 60 seconds instead of
  taking very long; the log says so (#1391).

Fixed
- Hard crash of the PS5 (all ELF versions since 1.1): if you left PS5
  Cleanup as an ELF, came back to it and then left or closed it again,
  the PS5 could switch off at once. The ELF now starts its screen as a
  normal app - it is the same program as the app with its own tile. If
  you press the tile while PS5 Cleanup is already running, it comes
  straight to the front.
- Options react at once: the highlight in the options menu follows
  every button press without delay (app and ELF).
- Going back to an older ELF (1.7 or earlier): remove PS5 Cleanup 1.8
  first (choose "Remove" at the end of a deletion), otherwise the older
  ELF does not start.
- A tile stayed with "the game is running" although the game was closed
  (#1736): if a helper like Kraken Mount was quit before the game, its
  mounts stayed stuck in the game's area. When no program of the game is
  running anymore, PS5 Cleanup now releases these leftovers and deletes
  the tile. Nothing inside them is deleted.
- A store could not be deleted (Device busy, #1630, #1647, #1368): when PS5
  Cleanup ran as an app while a store or another app was still open,
  that app held on to its files. It is now closed before deleting.
- Old games got stuck (#1443): if the ID of an old game was also noted
  as a purchase at another game (bundle, or PS4 and PS5 version), PS5
  Cleanup changed nothing at all. Now the leftover is taken out; the
  purchase data of the other game stays untouched.
- Backport stayed after its game was deleted: a backport is protected as
  long as its game is installed - but when the game was deleted, the
  backport stayed behind as a leftover, also with "Clean up everything".
  Now it goes together with its game. It stays only if the game stays
  (e.g. a second copy on a kept M.2). It is deleted last, and only once
  the game is really gone.
- Folders with leftover update files of a game deleted long ago counted
  as a game and stayed.
- Crash while checking the selection in rare cases.
- Tool and collection folders were sometimes assigned to a game only
  because a file in them named its ID (#1363, #1372).
- Empty game folder: when Sony removed the tile but left the empty game
  folder, PS5 Cleanup waited 5 minutes per game. Now it goes on after 20
  seconds and removes the folder (#1498, #1277).
- PS4 and PS5 games stayed whose ID was also in Sony's add-on table, for
  instance because of a bought DLC. Now the tile is removed; the add-on
  rows stay untouched, like purchase notes (#1585, #1670).

Known limitations
- If a game is listed at a place in Sony's database that PS5 Cleanup
  doesn't know yet, it stays - on purpose. The log names the place.


NEW IN 1.7
----------
New
- French and Italian in the ELF, the app and browser control. The
  language follows your PS5; Square on the start screen switches it.
- Locked folders are taken over: if PS5 Cleanup gets stuck at a folder
  inside a program folder - neither by itself nor as its owner - it
  becomes the owner, opens it and deletes it. On every level and for
  every owner, with no special rule for single tools. If the folder stays
  for another reason, it gets its owner and permissions back. Sony areas
  and mounted folders stay off-limits. Every takeover is in the log.
- Start page: what is new instead of the download list, "How it works"
  as three tiles.

Improved
- "Clean up everything" counts the same on every drive: the games whose
  data really goes and, separately, tiles whose game stays elsewhere
  (e.g. on the USB stick). The warning uses the same numbers.
- Older logs stay after a selection and are listed one by one under PS5
  Cleanup - you decide if they go (see Log under DETAILS).
- Tiles with a shared game group (e.g. two tiles of one tool) now show up
  when no files are left. They are removed through Sony.
- Half-registered tiles without files: if Sony refuses, PS5 Cleanup takes
  them out of Sony's list itself - now also with a package ID, but only
  if no file is left on any drive.
- Triggers that other tools leave in Sony's list only hold back the
  removal if they concern the tables PS5 Cleanup changes (#1290, #1098).
  If a tile stays on purpose, the log gives the reason (#1277).
- A program file ending in -PS5 (e.g. nexHEN-PS5.elf) is listed with its
  data folder under Apps.
- Updates and add-ons on the M.2 or extended storage are listed in the
  block of their ShadowMount game (the known limitation of 1.5 and 1.6).
- Program folders with a non-empty backup folder (e.g. backup,
  savexport, dump) are red.
- The app update also renews name and picture of the tile.
- Copies of system folders (NPXS...) on the M.2 or USB can be deleted,
  unless they are mounted.
- PS5 LiteJB is recognized as a jailbreak entry point.
- Long names move to a second line, get smaller first and are only then
  shortened.

Fixed
- Folders with unusual permissions stayed with "Permission denied" or a
  safety stop: root folders with permissions 000 (#1293), read-only
  folders, the collection folder homebrew without a program ID (#1189)
  and folders with mixed owners. Now they go on the first try.
- An empty read-only folder on the USB drive stayed (#1293).
- Scanning could hang while the log was written to a slow drive.
- Log: some lines were half translated in Spanish, Portuguese, French
  and Italian. It is now German or English throughout.

Known limitation: a tool that keeps running in the background (e.g.
nexHEN) creates its folder again right away, so its entry is only partly
removed. Restart the PS5, don't load the tool, delete again.

NEW IN 1.6
----------
New
- Start the new version right away: after "Get update", the button
  "Start the new version" starts the version you just downloaded - on
  the TV, in the app and in the browser. Only the checked, unchanged
  file is started. Applies to updates from 1.6 on.
- ShadowMount+ backports: every backport is its own entry in the block
  of its game. While the game is installed or its game file is in a
  ShadowMount+ search folder, the backport stays locked. Once the game
  is gone, it is offered as a leftover.

Improved
- Every deleted entry is checked again: if a program recreates something
  right away, the entry shows as "partly removed".
- Fewer "content unclear" entries: the most common leftovers from your
  feedback now show up with their program (e.g. VIVR, Playtendoh,
  EglantinePS5, Itemzflow, Y2JB Installer, Orbit Store, garlic-savemgr,
  Leonida Loader, LegacyJB, PS5SX2, ViceTuner, PS5 Download Manager,
  Prospero Manager).
- The download folder of Overdrive and Jobee'sLair (/data/downloads) is
  named as such.
- Payload Manager: a program file whose name says nothing belongs to its
  program through its folder.
- Emulator folders with your games, keys and saves are red and can only
  be selected one by one.
- Games are found more thoroughly: also inside program folders and
  deeper in folders on the USB drive and the M.2.
- Scanning with progress: reading the program files is its own step with
  a percentage (feedback #812).
- Deleting large entries: PS5 Cleanup shows how long an entry has been
  running and how many files it has. Long names are no longer cut off.
- If a folder is only briefly unreadable, PS5 Cleanup tries up to three
  times.
- Less memory: a file that is read in full now needs its size in memory
  only once instead of up to three times (feedback #866). If a file is
  too large, PS5 Cleanup says so instead of crashing.
- The background part is now called ps5cleanup.elf instead of
  payload.elf - under the old name it could be caught by tools that
  close programs with that name.
- Start: if a previous instance does not quit, the start waits at most
  30 seconds.

Fixed
- Program folders that only their program may open (e.g. from isShelf,
  Padrino Store, Jobee'sLair, BlackBox) stayed with "Permission denied".
  PS5 Cleanup now deletes them as their owner (feedback #843, #1039).
- The app could crash from lack of memory with very many entries.
- App update while the app is open: the app files were renewed while it
  was running. Now the update waits until the app is closed.
- Unreadable folders stopped the scan or caused "Error in the process".
  They are now locked (feedback #899, #1095, #234). If the folder of a
  tile cannot be read, its updates and add-ons stay untouched as well -
  also on the M.2 and the extended storage.
- If only an empty folder was left after deleting, PS5 Cleanup stopped
  for safety. Now it says exactly that (feedback #969).
- A tile could not be removed from the list if one of its paths was
  already gone (feedback #364).
- The Windows recycle bin on the USB drive was read as a program.
- "Did you know?": "your biggest game" only knew the selected games.

NEW IN 1.5
----------
New
- Spanish and Portuguese in the ELF, the app and browser control. The
  language follows your PS5; press Square on the start screen or choose
  Options -> Language to switch. The log stays in English so it can be
  read for support.
- App update by loading the new ELF: if the ELF is newer than the
  installed app, it brings the app and the ELF inside it up to date. No
  need to copy folders via FTP.
- After sending feedback the PS5 shows its number ("Feedback #123 sent -
  thank you!").

Improved
- Clear console and drive display: model series (PS5, PS5 Slim, PS5
  Pro, first or second model, Digital Edition) and a clear drive card
  (built in, paired, not paired).
- Better order in the list: a program file of an app with a short name
  is listed in the app's block if the file itself names that app.
- Data folders whose name matches a game's initials or internal name
  exactly are listed in the game's block. One rule for
  all games: at least 4 characters, and only one game may fit.
- Install files in an app's data folder are listed in that app's block.
- Captures from the system menu no longer count as a game.
- USB drive: unknown folders are labeled "content unclear" instead of
  "download again"; FOUND.000 is named as such.
- Payload Manager keeps running when only single payloads are deleted.
  Background programs keep running when only saved data, trophies,
  screenshots or videos are deleted.
- Empty ShadowMount mount folders are tried one by one - one that hangs
  no longer stops the others (feedback #482).
- Pictures and videos: if Sony refuses a capture or needs longer than
  30 seconds, PS5 Cleanup carries on with the rest and checks the slow
  one again at the end (feedback #796). In the app it waits up to 15
  seconds for the app's signal (feedback #510).
- If Sony refuses to delete a game, there is a second try after 5
  seconds; the log names the code and the reason (#452, #731).
- More precise log: on errors the full path, owner, permissions and
  step (feedback #751); also the background programs, everything found,
  how long reading the program files took, and delete entries of 10
  seconds or more (feedback #783, #812).
- Clearer texts: "Sony needs a bit longer, please wait" instead of
  "attempt 2 of 3" (feedback #348). If only the PS4 protection kept
  something, the closing line says exactly that (feedback #587).

Fixed
- Add-ons and updates of ShadowMount games were listed as leftovers
  under "Other". They now belong to the game and only go with it.
- Folders without access rights (some homebrew games, VLC) stayed. PS5
  Cleanup now releases the rights first and deletes them completely
  (feedback #454, #669, #692, #710, #714, #718).
- Homebrew apps with private folders could stop
  halfway, and private folders that even their own program may not
  open held up a whole game. Both fixed; copies of Sony data stay
  protected (feedback #744, #751).
- PS4 games: the web cache and add-on info are listed in the game's block
  and go with the game (feedback #587, #268, #312, #541).
- Delete question: "Stays (locked)" only counts what you selected.
- Deleting could stay at "Preparing ..." for minutes while the size of
  a very large folder was still being counted. The counting now stops
  right away, and each step shows what it is doing.
- Payload Manager: payloads it puts back while deleting count as
  "partly deleted".
- PS4 games with a fake license: no wrong note in the log any more.
- Log: a PS4 game without a name was listed in the technical part.
- Browser control on a phone held upright now fits the screen.
- "1 files / 1 folders" now reads "1 file / 1 folder".
- Spanish and Portuguese: accents on capital letters and long texts on
  the result page are no longer cut off.

Known limitation: an add-on or update on the M.2 SSD or a USB drive
that belongs to a ShadowMount game with its tile on the internal SSD
does not show up yet. After the game is deleted it appears as a
leftover at the next scan. Noted for a later version.

NEW IN 1.4
----------
New
- PS5 Cleanup as an app (optional): its own tile under "Media" with its
  own picture and start screen. PS5 Cleanup starts directly from the
  tile, without a browser or payload loader. The app contains the ELF
  and starts it through the ELF loader. See "AS AN APP".
- There is only ever one tile: with the app installed, a manually
  loaded ELF runs in the background and hands over to the app.
- Uninstall (in the app, Options): removes the app, tile, start folder,
  all of its own data and the logs on the console. See "UNINSTALL".
- The ELF can still be used without the app, as in 1.3, also without
  ShadowMount+.
- New look: new logo (also on the tile), smooth transitions between the
  areas and an evenly filling progress bar.

Improved
- Faster scanning: large files on the console are no longer read one by
  one during the scan. With many payloads and homebrew data, this took
  up to 25 seconds on some consoles (feedback #119).
- If ShadowMount is not running, deleting starts without an 8-second
  wait.
- App data on USB drives is removed with the app's checkbox, as long as
  it contains no games, images, PKG files or archives. Area selection
  and "Clean up everything" still exclude USB drives.
- Kraken Mount is closed before deleting. Mounts it left behind are
  released and the tile is removed. If that is not possible, the entry
  states the reason and what to do (feedback #260).
- Browser control is reachable again automatically after rest mode.
- Feedback now also includes the system language (language code only)
  and the edition used (app, ELF or browser). This shows me which
  languages PS5 Cleanup should offer next.

Fixed
- Apps with an unreadable subfolder were locked and can now be deleted
  (feedback #211, #312, #320).
- An NPXS folder in program data blocked the deletion. NPXS folders that
  are not mounted are now deleted along with it (feedback #276, #323).
- Wrong hint "Is this tool running right now?" after a safety stop
  (feedback #276).
- With ps4mount not running, its PS4 games were wrongly shown as
  "installation data MISSING" (feedback #120).
- With ShadowMount not running, the misleading message "ShadowMount does
  not respond" appeared although Kraken Mount had mounted the games
  (feedback #260).
- The data folder of Kraken Mount appeared under "Other" instead of
  with Kraken Mount.
- Payloads in .bin format showed no picture from the Payload Manager
  catalog.
- The M.2 hint appeared even without an M.2 drive installed.

Changed
- The log folder is now called PS5-Cleanup-Logs (files
  ps5cleanup_log_...). Existing PS5-Cleanup-Protokolle folders from 1.3
  are still recognized. See "Log" under DETAILS.

Thanks to everyone who sent feedback and logs.

Older changes are listed on GitHub under Releases:
https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases


THE PROGRAM NEVER TOUCHES
-------------------------
- System software and disc drive pairing
- User account, activation and real licenses
- Sony system apps and system settings
The PS5 app changes Sony's databases only selectively: the entries of
deleted saved data, broken add-on information of a game you delete, tiles
that a tool entered directly into Sony's app list and that you select for
deletion, and the entries of games whose files were deleted outside Sony.
Each of these changes is checked first and made completely or not at all.


WHAT CAN GO (you choose)
------------------------
Everything is in three tabs, each tile with picture, name and size.
[1] Games - on the internal SSD, M.2 and extended storage (USB hard
    drive), the location is shown. In the tile: game, updates and every
    DLC can be selected individually (the game takes its updates and DLC
    with it), installation files (.pkg), data, pictures and videos.
[2] Media - normal apps and homebrew tools with their data and their ELF
    file. Programs without a tile of their own are listed one by one
    below, programs on the USB drive are together in one tile.
[3] More - one tile each for saves, trophies, pictures & videos without a
    game, Other (error reports, temporary files, unknown folders and
    anything where it is not certain who it belongs to) and Jailbreak
    (only what your jailbreak needs to start; can only be selected
    individually, never part of "Clean up everything").
Leftovers of deleted games are listed with their game under "No longer on
the console".
Empty areas are not shown. Entries outside the internal SSD (M.2,
extended storage, USB drive): if any are selected, there is a separate
confirmation. Files on a USB drive can only be selected individually.
With "Clean up everything" you add the M.2 yourself - otherwise it stays
untouched. Extended storage always stays untouched: games on it stay,
but their tile info, tile images, saves and trophies on the internal SSD
go (without PSN the tile image may be missing afterwards).


IMPORTANT
---------
- NO "Rebuild Database" (see above). Whatever PS5 Cleanup had to leave
  unchanged is shown at the end with the reason on the result screen.
- Console suddenly turns itself off? Some modified PS4 packages, mostly
  updates with DLC built in afterwards, contain broken add-on entries.
  When the PS5 reads them in the background, it crashes and turns off -
  even if the game is not running. PS5 Cleanup detects such games while
  scanning and shows "WARNING: broken add-on entries". Fix: delete this
  game with PS5 Cleanup (the entries are repaired first) and install it
  again with an unmodified update.
- Deleted data is gone for good - including saved data you did not back
  up first.
- PS5 Cleanup closes the open game when it starts - save first.
- Nothing is deleted until you confirm (hold Cross for 2 seconds or type
  DELETE) - and never in test mode. The safe choice is preselected in
  every question. If a size has not been counted yet, the program counts
  it first - NOTHING is deleted while it does. "Back to selection" =
  nothing happens.
- After "Clean up everything" you have to set up your jailbreak tools
  again. The jailbreak entry points themselves are never part of it - they
  only go if you tick them individually.
- If the program reports an error while scanning, nothing is deleted -
  just scan again. Better to cancel than to delete with an incomplete
  list.
- If an M.2 is installed but the program reports "No M.2 SSD found": do not
  delete, restart the PS5 instead.
- Use at your own risk. Errors are possible. Back up saved data, pictures,
  videos and anything else important to you first.
- If there are problems: in the Options, "Save log" saves the log to the
  USB drive (Square shows it). Please send it to me (see "FEEDBACK" and
  "Log" under DETAILS).


DETAILS (only if you want to know exactly)
------------------------------------------

Disc drive pairing
  On Slim and Pro, the detachable disc drive is paired with the console.
  The program reads and shows the pairing status. It never touches system
  software or system settings. The original PS5 has a built-in drive
  without pairing, Digital Editions have none.
  The display tells apart: "Disc drive paired (online)", "Disc drive
  paired (factory)", "Disc drive paired", "No disc drive paired", "Pairing
  not finished" and "Unpairing not finished" (started but not completed)
  and "Pairing not readable" (no valid answer). The PS5 cannot tell
  whether a drive was ever paired with another console.

Closing programs
  When it starts, PS5 Cleanup closes the game that is currently open -
  save first.
  Before deleting, PS5 Cleanup closes the loaded programs running in the
  background - otherwise they would recreate deleted items right away.
  The jailbreak (loader, kstuff, etaHEN, onionHEN, Byepervisor), nanoDNS,
  the Payload Manager and the FTP servers keep running - unless exactly
  they are selected for deletion. ShadowMount, ps4mount and Playden are
  stopped in their own way. PS5 Cleanup itself always keeps running.
  Afterwards, load again what you need or restart the PS5 (recommended).

ShadowMount games
  The menu only has a tile; the game itself is on the M.2, the internal
  SSD or the USB drive. If the game is deleted, the tile always goes with
  it. If only the tile is deleted, it comes back once ShadowMount is
  loaded again. If a game file sits behind a link, only the tile is
  offered - never the other file. While the Game Compressor is working,
  the affected game is locked.

M.2 SSD
  The folders on the M.2 are expanded: every game and file in them is its
  own entry. The folders themselves stay. An empty folder is only removed
  if it is still empty when deleting.

Sizes
  Right after the scan, the program counts the size of every entry in the
  background and shows it. "min." means: not fully counted (very large
  or not readable).

Trophies
  Each game is shown as one block. At the top the trophy list: the
  description of the trophies the game brings along (names, texts,
  images). Below it the trophy progress: which trophies an account has
  already earned - with several accounts, one per account. Both are stored
  in different places and can be ticked separately. Deleting progress:
  trophies synced with PSN come back the next time you start the game,
  never-synced ones are gone. "Clean up everything" does not delete trophy
  lists of games that stay.

Assignment (which data belongs to which tile?)
  Only what is clearly proven goes under a tile: folders with its ID,
  folders with its name (ignoring case, spaces and hyphens, "+" counts as
  "plus"), folders whose name matches a game's initials or internal name
  exactly (at least 4 characters, and only one game fits), a file next to
  its folder whose name starts with the folder's name - and whatever its
  program names itself. For this PS5 Cleanup reads the program files of
  the tiles (app folders, homebrew folders, payloads); nothing is changed.
  If two tiles fit equally well or a program could not be read completely,
  nothing is guessed: the entry stays under Other. Anything only assumed
  is listed in the app's block with its own checkbox - ticking the block
  leaves it out, "Clean up everything" takes it. Leftovers of a program
  that is no longer installed stay under Apps with that program if they
  clearly belong to it. ELF files are never assigned via another app's
  program - a program often names other tools it only uses.

Collection folders
  If a program keeps games, saves, ROMs or backups in collection folders
  inside its data folder under /data, such as games, saves, roms or
  backups, each item in them is its own entry. What clearly belongs to
  exactly one item, such as its cloud copy, goes with it. Anything that
  could belong to more than one item stays with the program, and so does
  everything else in the data folder. A collection folder with links in
  it, or with very many items, stays whole with the program. Folders of
  the jailbreak, of ShadowMount and of Playden are not split. The
  program's settings stay a separate entry.

Playden
  Games from Steam, GOG, Epic and EA and imported games are recognized and
  removed together with their entry in Playden's game list; their saved
  data is listed with image and name under Saved data. Playden's own data
  is marked red, because without it Playden no longer starts. If Playden
  is in the middle of setting a game up, the game stays unchanged - let
  Playden finish, then delete again.

Jailbreak protection
  The entry points your jailbreak starts from are detected and never
  ticked automatically - neither by selecting the whole area nor by "Clean
  up everything". Ticking or deleting them shows a warning. Detected:
  YouTube (Y2JB), Netflix ('N Hack), Lua jailbreak (the known Lua games
  and their saves), PS2 save jailbreak (Okage, Star Wars Racer Revenge,
  Jak X), Ren'Py jailbreak (yarpe), PS5 LiteJB, WebKit Autoloader (tile
  and the browser's offline storage, also PSH5/Goldengames) and the
  browser storage. Only what the jailbreak needs to start is protected.
  Jailbreak tools (etaHEN, Payload Manager, autoloader settings, update
  packages, ELF files) stay selectable as usual.

Test mode
  At start, test mode is on and "TEST MODE" is shown at the top. The app
  shows everything like real deleting, but the delete buttons are locked -
  if you press them, the app tells you that test mode is on. Restoring a
  backup is locked as well: Triangle on the Restore tab only shows the
  notice to switch test mode off with the Options button. Backing up,
  however, also works in test mode (it only copies, everything on the PS5
  stays). To switch test mode off: Options, "Test mode". The app does not
  remember this.

Stopping a deletion
  While deleting, holding Circle for one second stops deleting after the
  current entry. An entry is never cut off halfway. All others stay
  unchanged and are listed that way on the result screen. PS5 Cleanup
  then does not remove itself, so you can continue later.

Result
  The result screen shows every entry: deleted, partly, unchanged or
  error. If anything is left over, the reason and what to do are shown
  right below it. "Try again" scans again and ticks exactly what is left.

Log
  Options, "Save log" shows the log (Square) and saves it to the USB drive
  - at any time, even without deleting anything and in test mode. PS5
  Cleanup also saves it as a file by itself
  (ps5cleanup_log_<date>_<time>.txt) - with a USB drive right at start,
  otherwise at the latest before deleting. If it cannot be saved anywhere,
  PS5 Cleanup does not delete. It is saved on the USB drive; if there is
  none, or it is full or not writable, on the internal storage in the
  folder /data/PS5-Cleanup-Logs; if that is full too, on the M.2 in the
  folder PS5-Cleanup-Logs. Every run gets its own file. Up to 1.3 the
  folders were called PS5-Cleanup-Protokolle - old logs are treated the
  same way. The folders themselves are never offered for deletion; older
  logs in them are listed one by one under PS5 Cleanup and only go if you
  tick them - never the current one. If PS5 Cleanup removes itself
  completely (Uninstall, or "Remove" at the end), its logs on the internal
  storage and the M.2 go with it - those on the USB drive always stay. If
  the removal does not fully work, all logs stay. "Clean up everything"
  removes old logs on the internal storage and the M.2 as well - never the
  current one, never those on the USB drive. Fetch them over FTP or with a
  file manager.

Privacy - what PS5 Cleanup keeps and sends
  On the PS5, PS5 Cleanup keeps nothing except its own tile (and the
  app, if you copy it), its logs (USB drive, otherwise on the PS5), a
  note list on the USB drive (ps5cleanup_merkliste.txt: path, size, date
  and checksum of each program file, the folder names the program
  mentions, the Kstuff-NG version and a stamp of the program version -
  so the next scan is faster) and your backup, if you back up (it also
  holds the name and account ID of your accounts). No settings.
  "Uninstall" in the app (with the ELF alone, "Remove" at the end of
  deleting) removes this from the console again; logs, note list and
  backup on the USB drive stay, and so does a backup on the M.2. The
  note list is listed under PS5 Cleanup and can be deleted there; it is
  created again at the next scan.
  - Update notice: at start, PS5 Cleanup asks GitHub (api.github.com)
    once for the latest version. Only this request is sent - as when
    opening any website, GitHub sees the internet address. Without
    internet nothing happens.
  - Get update: only if you choose it in the Options. Then PS5 Cleanup
    downloads the new version from GitHub and checks it before saving it
    (see UPDATES). It is not run automatically.
  - Browser control: the page comes from the PS5 itself and only answers
    devices in the home network. Nothing goes to the internet. Nothing
    stays in the browser except the tile images in its cache (10 minutes
    at most).
  - Start page and name list: at start and when you change the language,
    PS5 Cleanup fetches the start page notes and the current list of
    homebrew names from the feedback server
    (feedback.ps5cleanup.workers.dev). Only the request, version details
    and the language code are sent - as when opening any website, the
    server sees the internet address. Without internet nothing happens.
  - Feedback: see below. No feedback goes out without your "Send".

Feedback (optional)
  The screen comes at the end before "Restart" or "Quit", and at any
  time via Options, "Give feedback". "Without feedback" always works.
  When the screen opens, the PS5 briefly checks whether it can reach the
  feedback server (only the request is sent). The right side of the
  screen shows the key parts of what would be sent. In total it is:
  - PS5 Cleanup version, normal or test version, build stamp
  - whether the app, the ELF or the browser was used; the PS5 system
    language (only the language code, no country)
  - model number, firmware, disc drive pairing status
  - jailbreak entry points set up, connected storage (M.2,
    extended storage, USB drive), ShadowMount
  - numbers: entries per area, selected, deleted, errors, memory use,
    space freed, duration; whether "Choose yourself" or "Clean up
    everything"
  - folders that could not be read, only as area, reason and count - no
    paths
  - counters from Sony's title list
  - for errors, up to 16 short codes: step, kind of entry, location and
    error code, plus the program's short code
  - your answer ("all good" or "something did not work"), with "did not
    work" optionally what went wrong (Something missing, Wrongly grouped,
    Deleting failed, Hangs / crashes), and, if you like, a short note (up
    to 200 characters)
  - with internet: the names of the loaded programs that are running -
    names only, no paths
  - with internet also the cleaned log. It contains names of games and
    apps and folder paths of your console; IP, e-mail and MAC addresses,
    serial numbers, the user ID and the console ID in the name of the
    backup folder are removed beforehand.
  Never included: accounts, passwords, IP and MAC addresses, serial
  number.
  With internet, the PS5 only sends once you choose "Send". Without
  internet it shows a QR code - it only holds the details and numbers,
  not the log (that stays on the USB drive). Nothing is stored until you
  tap "Send" on your phone. Personal details someone types into the text
  field (IP, e-mail and MAC addresses, serial numbers, long numbers) are
  already removed by the PS5 before sending - "Your note" shows exactly
  what is sent. As with any website visit, the server briefly sees the
  internet address - it is not stored. The page runs on Cloudflare:
  https://feedback.ps5cleanup.workers.dev (privacy notice there under
  /datenschutz).
  On request your feedback is deleted: open an issue on GitHub
  (https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) and mention
  its number, shown after sending (or roughly the time and model).

System folder
  Homebrew tiles create an empty folder in the write-protected system
  area (/system_ex). So that PS5 Cleanup can remove it together with the
  tile, it makes this area writable, with the same command as ShadowMount,
  and leaves it that way until the next restart, as ShadowMount does
  too. The restart restores the write protection. Only empty folders of
  selected tiles and start folders that Sony first confirms are really
  left over are deleted there - never Sony's files.

Language
  The language follows the PS5 system language (German, Spanish,
  Portuguese, French, Italian, Arabic, Russian, Polish or Turkish,
  otherwise English). Square on the start screen switches it (Deutsch ->
  English -> Español -> Português -> Français -> Italiano -> العربية ->
  Русский -> Polski -> Türkçe), also after scanning (then it scans again).
  In all languages except German and English the log is in English.

Files
  ps5cleanup_v2.1.elf          the PS5 app (starts in test mode)
  README_EN.txt                this guide (English)
  LIESMICH.txt                 this guide (German)
  LEEME.txt                    this guide (Spanish)
  LEIAME.txt                   this guide (Portuguese)
  LISEZMOI.txt                 this guide (French)
  LEGGIMI.txt                  this guide (Italian)
  README_AR.txt                this guide (Arabic)
  README_RU.txt                this guide (Russian)
  README_PL.txt                this guide (Polish)
  README_TR.txt                this guide (Turkish)
  LICENSE                      the license of the PS5 app (GPL-3.0)
  HINWEISE_LIZENZEN.txt        components by other authors and the MIT
                               license of the former Windows version
  LIZENZ_ZUSATZ.txt            additional terms on name and origin (from 2.0
                               on)
  SHA256.txt                   checksums of the files
  Separate download (optional):
  PS5Cleanup_App_2.1.zip       the app with its own tile, starts PS5
                               Cleanup by itself (see AS AN APP)
  The source code is on GitHub:
  https://github.com/xXBneutzerNameXx/PS5-Cleanup


LEGAL
-----
PS5 Cleanup is an unofficial, independent community project by da_Chris86.
It is not affiliated with, endorsed by, or sponsored by Sony Interactive
Entertainment. PlayStation and PS5 are trademarks of Sony Interactive
Entertainment Inc.

License: the PS5 app is licensed under the GNU General Public License v3.0
or later (GPL-3.0) - Copyright (c) 2026 da_Chris86. The code of the former
Windows version is licensed under the MIT License. Details and components
by other authors in HINWEISE_LIZENZEN.txt.

PS5 Cleanup is free of charge. You always get it for free at
https://github.com/xXBneutzerNameXx/PS5-Cleanup - if you paid for it
somewhere, you didn't have to. Modified or self-built versions must not be
presented as versions by da_Chris86 (LIZENZ_ZUSATZ.txt).

Developed by da_Chris86 with Claude (Anthropic). Independent code review:
Claude Code. Idea, requirements and the tests on the real console come
from da_Chris86.
