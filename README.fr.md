<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Nettoie ta PS5, sans réinstallation ni réinitialisation">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 **Français** · 🇮🇹 [Italiano](README.it.md) · 🇸🇦 [العربية](README.ar.md) · 🇷🇺 [Русский](README.ru.md) · 🇵🇱 [Polski](README.pl.md) · 🇹🇷 [Türkçe](README.tr.md)

**Nettoie ta PS5 comme si elle venait d'être configurée – sans réinstallation ni réinitialisation.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2014.42-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![License](https://img.shields.io/badge/License-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Télécharger PS5 Cleanup 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Un seul fichier suffit : <code>ps5cleanup_v2.1.elf</code>. En option : l'appli avec sa propre vignette, <code>PS5Cleanup_App_2.1.zip</code>.</sub>

<sub>Fonctionne sur PS5, PS5 Slim et PS5 Pro avec les firmwares 4.03 à 14.42 – détails dans <a href="#compatibilité">Compatibilité</a>.</sub>

</div>

> [!IMPORTANT]
> **La 2.1 a été améliorée le 2 janvier 2027.** Si tu as téléchargé la 2.1 avant 22:00 (heure allemande), télécharge-la encore une fois, s'il te plaît. PS5 Cleanup ne peut pas te proposer lui-même le nouveau fichier, car le numéro de version reste le même.
> - Supprimer beaucoup d'images et de vidéos d'un coup est bien plus rapide et demande beaucoup moins de mémoire.
> - Un dossier vide que la PS5 ne libère qu'après un redémarrage n'est plus signalé comme une erreur (#4365).
> - De nouvelles applis sont reconnues. Si deux applis partagent un dossier et que tu n'en supprimes qu'une, le dossier reste.

<div align="center">

[En bref](#en-bref) · [Mode d'emploi](#mode-demploi) · [Ton retour](#ton-avis) · [Communauté](#community-fr)

<img src="bilder/2.0/ergebnis-en.jpg" width="100%" alt="PS5 Cleanup après l'analyse : ce qu'il y a sur la PS5">

<sub><b>Après l'analyse :</b> ce qu'il y a sur ta PS5 – Jeux, Médias et Plus. Rien n'a été modifié.</sub>

</div>

<details>
<summary><b>📸 Plus de captures d'écran</b> (choisir, vignette ouverte, sauvegarde et restauration – clique pour déplier)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/2.0/kacheln-en.jpg" alt="PS5 Cleanup 2.0 – Choisir"></td>
<td width="33%"><img src="bilder/2.0/geoeffnet-en.jpg" alt="PS5 Cleanup 2.0 – Vignette ouverte"></td>
<td width="33%"><img src="bilder/2.0/backup-en.jpg" alt="PS5 Cleanup 2.0 – Sauvegarde et restauration"></td>
</tr>
<tr>
<td><b>Choisir :</b> chaque jeu et chaque appli est une vignette avec image, nom et taille. Rien n'est coché d'avance.</td>
<td><b>Vignette ouverte :</b> tout ce qui lui appartient sur une seule page. À gauche : ce qui sera supprimé et ce qui se passe ensuite.</td>
<td><b>Sauvegarde et restauration :</b> sauvegarde données sauvegardées, trophées, images, vidéos et applis et restaure exactement ce que tu veux.</td>
</tr>
</table>

<sub>Les captures montrent l'appli en anglais. L'appli fonctionne en anglais, allemand, espagnol, portugais, français, italien, arabe, russe, polonais et turc ; la langue se change sur l'écran d'accueil.</sub>

</details>

> [!WARNING]
> **Ne choisis jamais « Reconstruire la base de données » :** Sony supprime alors les jeux que tu as installés toi-même à partir de fichiers PKG (PS4 et PS5).
>
> <details>
> <summary><b>À lire avant de commencer</b></summary>
>
> **Meilleur résultat :** redémarre la PS5, charge ton jailbreak et lance PS5 Cleanup. PS5 Cleanup ferme lui-même les programmes en cours avant de supprimer.
>
> **Sauvegarde et restauration :** garde une deuxième copie de tes données sauvegardées importantes (la fonction de sauvegarde de Sony ou le cloud PS Plus) et ne compte pas uniquement sur cette sauvegarde.
>
> **Menu de réparation de Sony :** avec PS5 Cleanup, tu n'as pas besoin de « Reconstruire la base de données ». Ne choisis jamais non plus « Réinitialiser la PS5 » ni « Réinstaller le logiciel système ».
>
> </details>

## C'est quoi ?

**PS5 Cleanup** remet une PS5 jailbreakée dans l'état d'une console fraîchement configurée – sans réinstaller ni réinitialiser le logiciel système. Il tourne **directement sur la PS5** (`ps5cleanup_v2.1.elf`, avec sa propre vignette sur l'écran d'accueil – en option comme appli, sans PC ni Homebrew Launcher, avec la DualSense sur ta télé – ou dans un navigateur sur ton téléphone ou ton PC), liste tout avec des noms lisibles et ne supprime que ce que tu choisis – certains jeux, des données sauvegardées et des trophées, ou tout d'un coup. Disponible en **anglais, allemand, espagnol, portugais, français, italien, arabe, russe, polonais et turc** (il démarre dans la langue système de ta PS5 si c'est l'une d'elles, sinon en anglais ; Carré sur l'écran d'accueil change la langue). Deux façons de nettoyer : **Choisir moi-même** (cocher des entrées une par une) ou **Tout nettoyer** (tout ce qui est sur le SSD interne d'un coup ; le M.2, c'est toi qui l'ajoutes, le stockage étendu et les lecteurs USB restent toujours intacts). Le logiciel système, l'appairage du lecteur de disque, le compte et les vraies licences ne sont jamais touchés, et la zone Jailbreak reste toujours. Au démarrage, le **mode test** est activé : tu peux tout regarder, rien n'est supprimé.

## En bref

| 🧹 Propre | 🛡️ Sûr | 🎮 Sur ta télé ou dans un navigateur |
|---|---|---|
| Vignettes, applis et jeux sont retirés par Sony lui-même – pas de vignettes vides, pas de reconstruction de la base de données | Le logiciel système, les comptes et les vraies licences ne sont jamais touchés. Les jeux ne sont supprimés que si tu les sélectionnes ou si tu utilises « Tout nettoyer ». Rien n'est supprimé avant ta confirmation | Sa propre vignette sur l'écran d'accueil, utilisation à la manette – ou dans un navigateur sur ton téléphone ou ton PC. L'ELF n'a besoin ni de FTP ni de lecteur USB |
| **📦 Une vignette par jeu et par appli** | **🧪 Mode test** | **📱 Ton retour directement depuis l'appli** |
| En l'ouvrant, tu vois tout ce qui lui appartient – attribué uniquement sur preuve, rien n'est jamais deviné | L'appli démarre en mode test : elle montre tout comme pour une vraie suppression et ne supprime rien tant que tu ne le désactives pas | Envoyé directement par la PS5 avec Internet, sinon par code QR sur ton téléphone – pas de compte, pas de mot de passe |

<details>
<summary><b>📋 Toutes les fonctions en détail</b> (clique pour déplier)</summary>

<br>

**🎮 Contrôle**

- Sa propre vignette sur l'écran d'accueil, contrôle à la DualSense sur ta télé – sans PC ni Homebrew Launcher
- Contrôle par navigateur sur ton téléphone ou ton PC, dans ton réseau domestique, sans identification – la même appli ; pour supprimer, au lieu de maintenir ✕, tu coches « J'ai vérifié ce qui sera supprimé » et tu cliques sur « Supprimer maintenant »
- Vue d'ensemble en un coup d'œil : modèle, firmware, points d'entrée du jailbreak configurés, appairage du lecteur de disque et espace libre
- Taille de chaque entrée directement dans la liste (calculée en arrière-plan)
- En option comme appli avec sa propre vignette dans Multimédia (avec ShadowMount+) – il suffit de toucher la vignette : l'appli apporte l'ELF avec elle et le lance toute seule, il n'y a toujours qu'une seule vignette
- « Désinstaller » dans l'appli (Options) retire PS5 Cleanup avec sa vignette, l'appli et les journaux sur la console – les journaux sur le lecteur USB restent
- Anglais, allemand, espagnol, portugais, français, italien, arabe, russe, polonais et turc – PS5 Cleanup démarre dans la langue système de ta PS5 si c'est l'une d'elles, sinon en anglais ; Carré sur l'écran d'accueil change la langue
- Journal à tout moment dans les Options (« Enregistrer le journal ») ; PS5 Cleanup l'enregistre aussi tout seul dans un fichier – avec un lecteur USB dès le démarrage, sinon au plus tard avant la suppression, sur le stockage interne ou le M.2
- Comme source à part dans le Payload Manager : Settings → Manage Sources → Add Source, puis `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json` – les nouvelles versions y arrivent toutes seules (idée et modèle : Strongt1me)

**🧹 Suppression propre**

- Un seul passage suffit – avant de supprimer, les programmes chargés en arrière-plan sont fermés ; le jailbreak, nanoDNS, le Payload Manager et les serveurs FTP continuent de tourner, sauf si ce sont justement eux qui sont choisis pour la suppression
- Vignettes retirées proprement par le service de désinstallation de Sony lui-même, images et vidéos par le service de suppression de Sony, données sauvegardées avec leur entrée dans la liste des données sauvegardées de Sony
- Chaque jeu et chaque fichier du M.2 listé séparément – les dossiers eux-mêmes restent, et le M.2 a sa propre confirmation
- Jeux ShadowMount : vignette seule ou jeu + vignette, ShadowMount+ est d'abord arrêté proprement
- Playden : les jeux de Steam, GOG, Epic et EA et les jeux importés peuvent être retirés un par un – fichiers du jeu, vignette et entrée dans la liste de jeux de Playden en un seul passage ; Playden lui-même reste installé. Les jeux qui ne restent que dans la liste de Playden en sont retirés. Leurs données sauvegardées sont affichées avec image et nom dans Données sauvegardées, même pour les jeux déjà supprimés. Les données de Playden lui-même sont marquées en rouge. Si Playden est ouvert, PS5 Cleanup le ferme d'abord
- À la fin : écran de résultat avec chaque entrée – si tout a été supprimé : ✕ Redémarrer (recommandé) ou ○ Quitter ; s'il reste quelque chose, la raison s'affiche juste en dessous : ✕ Réessayer, △ Signaler un problème ou ○ Quitter

**🔎 Reconnaître et attribuer**

- Un bloc par appli et par jeu (la vignette en haut, tout ce qui lui appartient en dessous, attribué uniquement sur preuve – ID, nom ou le programme de l'appli elle-même)
- Noms lisibles et images dans trois onglets : Jeux (PS5, PS4 et ISO PS3) avec mises à jour et chaque DLC sélectionnables séparément, Médias (applis et programmes) et Plus (données sauvegardées, trophées, autres, jailbreak)
- Applis homebrew inconnues : leurs dossiers sont trouvés à partir de leurs fichiers de programme – ce qui n'est que supposé n'est jamais coché automatiquement
- Les dossiers de collection comme games, saves, roms ou backups dans le dossier de données d'un programme sont découpés dès que l'on voit clairement ce qui appartient à quoi : chaque jeu, chaque partie sauvegardée et chaque sauvegarde devient une entrée à part

**🛡️ Sécurité**

- Protection du jailbreak : YouTube (Y2JB), Netflix ('N Hack), jeux Lua, jailbreak par sauvegarde PS2, jailbreak Ren'Py (yarpe), PS5 LiteJB et un jailbreak WebKit enregistré hors ligne sont détectés et jamais cochés automatiquement ; les cocher ou les supprimer affiche un avertissement clair
- Analyser et cocher ne supprime rien – rien n'est supprimé avant ta confirmation (Choisir moi-même : maintenir ✕ 2 secondes, Tout nettoyer : taper `SUPPRIMER`)
- Mode test au démarrage : tout regarder, ne rien supprimer – à désactiver dans les Options ; la sauvegarde fonctionne aussi en mode test, la restauration seulement une fois désactivé

</details>

## Prérequis

- PS5 jailbreakée avec un chargeur de payloads ou le Payload Manager
- Pour l'ELF : pas besoin de PC, de FTP ni de lecteur USB
- Pour le contrôle par navigateur : un téléphone ou un PC dans le même réseau domestique que la PS5
- Seulement pour l'appli (facultatif) : ShadowMount+, et copier une fois le dossier de l'appli sur la PS5 par FTP ou avec un gestionnaire de fichiers

## Mode d'emploi

1. **Démarrer – deux façons :**
   - **ELF :** charge ton jailbreak, lance `ps5cleanup_v2.1.elf` depuis les [releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) avec ton chargeur de payloads ou le Payload Manager.
   - **Appli (facultatif) :** copie le dossier `PSCL00001` de `PS5Cleanup_App_2.1.zip` dans `/data/homebrew/` sur ta PS5. ShadowMount+ ajoute la vignette dans Multimédia – ensuite, il suffit de toucher la vignette. Pour mettre à jour, charge une fois le nouvel ELF depuis le dossier principal d'une clé USB ou par le Payload Manager – l'appli se met à jour toute seule.

   Le journal va sur un lecteur USB branché, sinon sur la PS5 (dossier `/data/PS5-Cleanup-Logs`). Pour utiliser plutôt ton téléphone ou ton PC, ouvre dans un navigateur l'adresse affichée en bas de l'écran d'accueil.
2. ✕ = *Analyser*, puis regarde tranquillement ce qui a été trouvé. L'appli est en **mode test** et ne supprime rien. Si la liste est bonne, désactive le mode test dans les Options.
3. ✕ = *Choisir moi-même* : ouvre une vignette avec ✕ et coche ce qui doit partir, □ = Continuer vers la suppression, sur l'écran de confirmation, maintiens ✕ 2 secondes – ou △ = *Tout nettoyer* : ajoute le M.2 avec ✕ si tu veux, tape `SUPPRIMER`, △ = Nettoyer.
4. À la fin, l'écran de résultat montre chaque entrée. Si tout a été supprimé : ✕ *Redémarrer* (recommandé) ou ○ *Quitter*. S'il reste quelque chose, la raison s'affiche en dessous : ✕ *Réessayer* (relance l'analyse et coche ce qui reste), △ *Signaler un problème* ou ○ *Quitter*. Avant de quitter ou de redémarrer vient le retour facultatif. Ensuite, lance ton jailbreak comme d'habitude.

**Plus simple avec le Payload Manager :** PS5 Cleanup y est disponible comme source à part – pas besoin de télécharger l'ELF et de le copier toi-même. Dans le Payload Manager, va dans Settings → Manage Sources → Add Source et saisis cette adresse :  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup apparaît alors dans la liste avec son icône et peut être lancé tout de suite. Les nouvelles versions sont proposées automatiquement à la prochaine actualisation des sources. Si « URL unreachable » s'affiche, la résolution de noms manque sur la PS5, en général parce que nanoDNS ne tourne pas.

**À propos de l'appli :** copie-la par FTP ou avec un gestionnaire de fichiers. L'appli apporte l'ELF avec elle et le lance toute seule via le chargeur d'ELF du jailbreak (port 9021). Si le chargeur ne répond pas, la vignette affiche « PS5 Cleanup non démarré » – charge alors l'ELF toi-même comme d'habitude, l'appli continue toute seule. Si la console affiche « CE-107750-0 » quand tu touches la vignette, il manque le droit de lancement : dans ton programme FTP, mets les droits du dossier `PSCL00001` et de tout son contenu sur 777 – ou charge une fois l'ELF, il règle les droits lui-même.

> [!WARNING]
> **Pas de « Reconstruire la base de données » :** cette option de Sony (mode sans échec) supprime les jeux que tu as installés toi-même à partir de **fichiers PKG (PS4 et PS5)** – il faut les réinstaller ensuite. Avec PS5 Cleanup, la reconstruction n'est pas nécessaire. Ne choisis **jamais** « Réinitialiser la PS5 » ni « Réinitialiser la PS5 (réinstaller le logiciel système) ».
>
> **Meilleur résultat :** redémarre la PS5, charge ton jailbreak et lance PS5 Cleanup. PS5 Cleanup ferme lui-même les programmes en cours avant de supprimer. Si ShadowMount ne s'arrête pas à temps, tout ce qui concerne ShadowMount reste intact par sécurité. Ce n'est pas une erreur : redémarre et supprime à nouveau.

Guide complet : [LISEZMOI.txt](docs/LISEZMOI.txt)

<details>
<summary><b>✨ Nouveautés de la 2.1 – uniquement des corrections</b> (clique pour déplier)</summary>

<br>

- **Trophées PS4 :** la sauvegarde, la suppression et la restauration fonctionnent maintenant aussi quand les compteurs de la PS5 ne correspondent pas à sa propre liste. Ce que tu coches revient, même si la PS5 a déjà des trophées pour ce jeu. Cela fonctionne dans n'importe quel ordre, aussi mélangés avec des trophées PS5 et après les avoir tous supprimés. L'aperçu de tes trophées PS4 n'est plus un élément à part dans la liste : PS5 Cleanup le garde à jour lors de la suppression et de la restauration. S'il est déjà endommagé, PS5 Cleanup demande après l'analyse s'il doit le réparer. Les trophées eux-mêmes ne sont pas modifiés.
- **Des vignettes et des applis restaient** si la PS5 répondait une fois lentement, si la base de données de Sony citait le jeu à un endroit de plus ou si le dossier de l'appli avait déjà disparu. Maintenant, elles partent.
- **Jeux via ps4mount :** PS5 Cleanup attend maintenant assez longtemps que ps4mount se ferme. Quand PS5 Cleanup était ouvert en tant qu'app, ps4mount ne se fermait jamais et les jeux restaient. Maintenant, cela fonctionne.
- **Playden :** les jeux de GOG, Epic et EA ainsi que les jeux importés peuvent maintenant être supprimés comme les jeux Steam. Si Playden ne répond pas tout de suite, PS5 Cleanup redemande au lieu d'abandonner.
- **Moins de restes :** si un seul fichier ne peut pas être supprimé, seuls ce fichier et les dossiers qui le contiennent restent. Tout le reste est supprimé. Si tu as coché des jeux sur le stockage étendu, le M.2 ou l'USB, ils sont maintenant aussi supprimés quand un autre programme a monté des jeux. « Tout nettoyer » ne touche toujours pas au M.2, sauf si tu l'ajoutes expressément. Les programmes en arrière-plan ont plus de temps pour se fermer.
- **Grands lecteurs USB :** les dossiers contenant des milliers et des milliers de fichiers sont analysés plus vite. Même avec une grande sauvegarde sur le lecteur, les tailles sont maintenant calculées en quelques secondes au lieu de plusieurs minutes.
- **Bons noms :** les sauvegardes et les restes de jeux supprimés portent maintenant le même nom que dans ta bibliothèque, et non plus « RebelSettings » par exemple.

[Tous les changements de la 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.1)

</details>

<details>
<summary><b>✨ Nouveautés de la 2.0 – firmwares 14.00 à 14.42, vignettes avec image, 4K avec la puce graphique</b> (clique pour déplier)</summary>

<br>

- **Firmwares 14.00 à 14.42 :** PS5 Cleanup y analyse, supprime, sauvegarde et restaure maintenant aussi – en ELF, en appli et dans le navigateur. Il faut kstuff ; pour l'appli, aussi ShadowMount+.
- **Des vignettes au lieu d'une longue liste :** tout se trouve dans trois onglets – Jeux, Médias et Plus. Chaque vignette montre l'image, le nom et la taille. En l'ouvrant, tu vois sur une seule page ce qui lui appartient : le jeu avec ses mises à jour et extensions, fichiers d'installation, données, images et vidéos. Les données sauvegardées et les trophées ont leurs propres vignettes dans Plus.
- **Fluide et net en 4K :** l'appli dessine maintenant avec la puce graphique de la PS5. En arrière-plan apparaît l'image du jeu que tu as sélectionné.
- **Images et vidéos une par une :** tu peux regarder chaque capture avec sa miniature et la choisir séparément, triées en captures personnelles et captures de trophées – y compris les captures HDR.
- **Les sauvegardes d'un coup d'œil :** si PS5 Cleanup est installé comme appli, sa vignette montre de quelle console et de quel compte vient chaque sauvegarde, sa date et sa taille. ✕ mène directement à la restauration.
- **Restaurer plus facilement :** tu n'as plus besoin de lancer un jeu ni de gagner un trophée pour que les données sauvegardées et les trophées reviennent. Ce qui manque, PS5 Cleanup le crée lui-même. Seul le compte doit encore être sur la PS5.
- **Jeux ouverts :** si tu veux supprimer ou restaurer les données sauvegardées ou les trophées d'un jeu encore ouvert, PS5 Cleanup te le dit avant et le ferme lui-même.

[Tous les changements de la 2.0](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.0)

</details>

Versions précédentes : [toutes les releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

## Compatibilité

La version 2.1 a été testée sur deux PS5 Pro (CFI-7121) avec les firmwares 13.60 et 14.42, la 2.0 aussi avec 12.00 et 14.23. D'après les retours, PS5 Cleanup fonctionne à partir du firmware 4.03. Sur les firmwares 14.xx, il faut kstuff ; pour l'appli, aussi ShadowMount+. Les firmwares au-delà de 14.42 ne sont pas encore testés : PS5 Cleanup s'y contente d'analyser et de sauvegarder – la suppression, la restauration et la désinstallation arriveront avec une mise à jour. Tu peux indiquer ta console et ton firmware dans [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Dépannage

| Ce qui se passe | Ce qui aide |
|---|---|
| La vignette affiche « PS5 Cleanup non démarré » | Le chargeur d'ELF du jailbreak (port 9021) ne répond pas. Recharge le jailbreak ou charge `ps5cleanup_v2.1.elf` toi-même – l'appli s'y connecte alors toute seule. |
| Le Payload Manager affiche « URL unreachable » | La résolution de noms manque sur la PS5, en général parce que nanoDNS ne tourne pas. |
| Une entrée reste parce qu'elle est « en cours d'utilisation » | Un jeu ou un programme utilise encore les données, souvent un jeu suspendu. Redémarre la PS5 et supprime à nouveau l'entrée. |
| Les jeux Playden ne peuvent pas être supprimés | Playden est en train de préparer un jeu. Laisse-le finir, puis supprime à nouveau. |
| La page du navigateur ne s'ouvre pas | L'adresse est affichée en bas à droite de l'écran d'accueil de PS5 Cleanup (en général le port 9100, sinon le prochain port libre jusqu'à 9109). Ton téléphone ou ton PC doit être dans le même réseau domestique. |
| Certaines entrées restent « par sécurité, car ShadowMount était encore actif » | ShadowMount ne s'est pas arrêté à temps – ce n'est pas une erreur. Redémarre la PS5, ne charge pas ShadowMount (ni Kraken Mount), supprime à nouveau. |
| Des images ou des vidéos restent et l'écran de résultat dit que ce n'est pas une erreur | Sony ne supprime les images et les vidéos que lorsque PS5 Cleanup est ouvert sur la télé – pas quand il tourne seulement en arrière-plan (contrôle par navigateur). Ouvre PS5 Cleanup depuis sa vignette et supprime à nouveau. |
| Des données sauvegardées restent parce que leur jeu est encore ouvert | Ferme complètement le jeu (même en arrière-plan) et supprime à nouveau. |
| Autre chose n'a pas marché | À la fin, envoie un retour avec « Non, quelque chose n'a pas marché » – le journal me montre ce qui s'est passé. Ou ouvre une [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## Ce que le programme ne touche pas

Le logiciel système, l'appairage du lecteur de disque, le compte utilisateur, l'activation, les vraies licences, les applis système de Sony et les paramètres système. Rien n'est installé ni réinitialisé. L'appli PS5 ne modifie les bases de données de Sony que de façon ciblée : les entrées des données sauvegardées supprimées, les informations d'extensions cassées d'un jeu que tu supprimes, les vignettes qu'un outil a inscrites directement dans la liste d'applis de Sony et que tu choisis de supprimer, ainsi que les entrées de jeux dont les fichiers ont été supprimés sans passer par Sony. Chacune de ces modifications est d'abord vérifiée et faite entièrement ou pas du tout.

## Vie privée

PS5 Cleanup ne garde rien sur la PS5 sauf sa propre vignette (et l'appli, si tu la copies), ses **journaux** (lecteur USB, sinon sur la PS5), une liste sur le lecteur USB des fichiers de programme déjà lus (pour que la prochaine analyse soit plus rapide) et ta sauvegarde, si tu en fais une. Aucun paramètre. « Désinstaller » dans l'appli (avec l'ELF seul, « Retirer » à la fin de la suppression) retire tout cela de la console ; les journaux, cette liste et la sauvegarde sur le lecteur USB restent, tout comme une sauvegarde sur le M.2.

<details>
<summary><b>Ce qui passe par le réseau</b> (clique pour déplier)</summary>

<br>

- **Avis de mise à jour :** au démarrage, PS5 Cleanup demande une fois à GitHub (`api.github.com`) quelle est la dernière version. Seule cette demande est envoyée – comme à l'ouverture de n'importe quel site web, GitHub voit l'adresse Internet. Sans Internet, il ne se passe rien.
- **Obtenir la mise à jour :** seulement si tu le choisis dans les Options. PS5 Cleanup télécharge alors la nouvelle version depuis GitHub et vérifie la taille, la somme de contrôle et que c'est bien PS5 Cleanup avant de l'enregistrer. Elle n'est pas lancée automatiquement ; si quelque chose tourne mal, l'ancienne version reste inchangée.
- **Contrôle par navigateur :** la page vient de la PS5 elle-même et ne répond qu'aux appareils du réseau domestique. Rien ne part sur Internet ; rien ne reste dans le navigateur sauf les images des vignettes dans son cache (10 minutes au plus). Une fois PS5 Cleanup fermé, la page disparaît aussi.
- **Écran d'accueil et liste de noms :** au démarrage et quand tu changes de langue, PS5 Cleanup récupère sur le serveur de retours (`feedback.ps5cleanup.workers.dev`) les messages de l'écran d'accueil et la liste à jour des noms de homebrews. Seuls la demande, les informations de version et le code de langue sont envoyés – comme à l'ouverture de n'importe quel site web, le serveur voit l'adresse Internet. Sans Internet, il ne se passe rien.
- **Ton retour :** voir [Ton retour](#ton-avis) – rien ne part sans ton « Envoyer ».

</details>

<a name="ton-avis"></a>
## Ton retour

**Directement depuis l'appli :** à la fin (avant « Redémarrer » ou « Quitter ») et dans les Options sous « Donner un retour », PS5 Cleanup demande brièvement si tout a fonctionné – c'est facultatif, « Sans retour » fonctionne toujours. Avec Internet, la PS5 l'envoie directement ; sans Internet, elle affiche un code QR pour ton téléphone – pas de compte, pas de PC.

<details>
<summary><b>Ce que contient ton retour</b> (clique pour déplier)</summary>

<br>

Il contient la version, l'édition (appli, ELF ou navigateur), la langue système (seulement le code), l'horodatage de compilation, le numéro de modèle, le firmware, l'appairage du lecteur de disque, les points d'entrée du jailbreak configurés, les stockages connectés, ShadowMount, des chiffres par zone, en cas d'erreur de courts codes d'erreur (étape, type d'entrée, emplacement, code), ta réponse et – si tu veux – une courte note. **Jamais inclus : comptes, mots de passe, adresses IP et MAC, numéro de série.** L'essentiel est affiché à droite de l'écran sous « CECI SERA ENVOYÉ » ; rien ne part tant que tu n'as pas choisi « Envoyer ».

**Avec Internet**, la PS5 envoie aussi le **journal nettoyé** (adresses IP, e-mail et MAC, numéros de série, ID utilisateur et ID de la console dans le nom du dossier de sauvegarde retirés) et les noms des programmes chargés en cours d'exécution (seulement les noms, pas de chemins). Le journal contient des noms de jeux et d'applis et des chemins de dossiers de ta console – pour qu'une erreur puisse être retracée. **Sans Internet**, le code QR ne contient que les informations et les chiffres, pas de journal ; rien n'est enregistré tant que tu n'as pas touché « Envoyer » sur ton téléphone. Comme pour toute visite de site web, le serveur voit brièvement l'adresse Internet – elle n'est pas enregistrée. La page tourne sur Cloudflare à l'adresse `feedback.ps5cleanup.workers.dev` ([avis de confidentialité](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en), en anglais). Sur demande, ton retour est supprimé : ouvre une issue sur [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) et indique son numéro, affiché après l'envoi (ou l'heure approximative et le modèle).

</details>

Plus de détails : par les [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) ou les [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (modèle, firmware et résultat dans [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) – idéalement avec le **journal**. Cela fonctionne aussi sans rien supprimer : dans les Options, « Enregistrer le journal » l'enregistre sur le lecteur USB – même en mode test.

<a name="community-fr"></a>
### 🗳️ Communauté PS5 Cleanup – ton avis compte !

**Quelle PS5 as-tu ?** Aide-moi à améliorer PS5 Cleanup sur les différents modèles de console et versions de firmware !

[**🗳️ Voter au sondage**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Rejoindre les discussions**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Signaler la compatibilité**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licence et remerciements

L'application PS5 (`2.1/`, `ps5cleanup_v2.1.elf`, `PS5Cleanup_App_2.1.zip`) est sous GPL-3.0 ou ultérieure (c) 2026 da_Chris86 ; le code de l'ancienne version Windows est sous MIT – texte de la licence : [LICENSE](LICENSE), composants de tiers : [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

PS5 Cleanup est gratuit. Tu l'as toujours gratuitement sur https://github.com/xXBneutzerNameXx/PS5-Cleanup – si tu l'as payé quelque part, ce n'était pas nécessaire. Les versions modifiées ou compilées par d'autres ne doivent pas être présentées comme des versions de da_Chris86 ([LIZENZ_ZUSATZ.txt](docs/LIZENZ_ZUSATZ.txt)).

Merci à [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), [BlackBearRevived](https://github.com/BlackBearRevived) (ps5-opengl), [OpenGNM](https://github.com/PS4-OpenGNM), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), aux créateurs de ShadowMountPlus et PS5Upload et à [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (bibliothèque de codes QR).

Merci à tous ceux qui aident avec des journaux et des retours – et merci de ta confiance dans PS5 Cleanup.

Développé par da_Chris86 avec Claude (Anthropic). Revue de code indépendante : Claude Code. Idée, exigences et tests sur la vraie console par da_Chris86.

**Utilisation à tes propres risques – ce qui est supprimé est perdu pour de bon.** Sauvegarde d'abord tes données sauvegardées, images, vidéos et tout ce qui compte pour toi. Projet communautaire non officiel, sans lien avec Sony. PlayStation et PS5 sont des marques de Sony Interactive Entertainment Inc.
