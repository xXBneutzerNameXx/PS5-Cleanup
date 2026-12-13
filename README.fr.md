<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Nettoie ta PS5, sans réinstallation ni réinitialisation">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 **Français** · 🇮🇹 [Italiano](README.it.md)

**Nettoie ta PS5 comme si elle venait d'être configurée – sans réinstallation ni réinitialisation.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2013.60-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![License](https://img.shields.io/badge/License-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Télécharger PS5 Cleanup 1.8](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Un seul fichier suffit : <code>ps5cleanup_v1.8.elf</code>. En option : l'application avec sa propre vignette, <code>PS5Cleanup_App_1.8.zip</code>.</sub>

<sub>Fonctionne sur PS5, PS5 Slim et PS5 Pro avec les firmwares 4.03 à 13.60 – détails sous <a href="#compatibilité">Compatibilité</a>.</sub>

</div>

<div align="center">

[En bref](#en-bref) · [Mode d'emploi](#mode-demploi) · [Ton avis](#ton-avis) · [Communauté](#community-fr)

<img src="bilder/1.8/ergebnis-fr.jpg" width="100%" alt="PS5 Cleanup après l'analyse : ce qu'il y a sur la PS5">

<sub><b>Après l'analyse :</b> ce qu'il y a sur ta PS5, par zone – jeux, applications, sauvegardes, trophées, captures d'écran et vidéos. Rien n'a été modifié.</sub>

</div>

<details>
<summary><b>📸 Plus de captures d'écran</b> (choisir, tout nettoyer, terminé – clique pour déplier)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/1.1/auswahl-en.jpg" alt="Choisir des entrées dans PS5 Cleanup"></td>
<td width="33%"><img src="bilder/1.1/alles-bereinigen-en.jpg" alt="Tout nettoyer : ce qui est libéré par stockage"></td>
<td width="33%"><img src="bilder/1.1/fertig-en.jpg" alt="Écran de fin avec avis"></td>
</tr>
<tr>
<td><b>Choisir :</b> chaque entrée avec l'image de sa vignette, son stockage et sa taille. À droite : ce qui sera supprimé et ce qui se passe ensuite. Rien n'est coché d'avance.</td>
<td><b>Tout nettoyer :</b> ce qui est libéré par stockage – avec un avertissement clair quand les jeux du M.2 sont supprimés aussi. Rien n'est supprimé avant que tu tapes SUPPRIMER.</td>
<td><b>Terminé :</b> ce qui a été supprimé, le journal sur la clé USB et ton avis par code QR.</td>
</tr>
</table>

<sub>Les captures montrent l'application en anglais. L'application fonctionne en anglais, allemand, espagnol, portugais, français et italien ; la langue se change sur l'écran d'accueil.</sub>

</details>

## C'est quoi ?

**PS5 Cleanup** remet une PS5 jailbreakée dans l'état d'une console fraîchement configurée – sans réinstaller ni réinitialiser le logiciel système. Il tourne **directement sur la PS5** (`ps5cleanup_v1.8.elf`, avec sa propre vignette sur l'écran d'accueil – en option comme application, sans PC ni Homebrew Launcher, à la DualSense sur ta télé – ou dans un navigateur sur ton téléphone ou ton PC), liste tout avec des noms lisibles et ne supprime que ce que tu choisis – des jeux isolés, des sauvegardes et des trophées, ou tout d'un coup. Disponible en **anglais, allemand, espagnol, portugais, français et italien** (il démarre dans la langue système de ta PS5 si c'est l'une d'elles, sinon en anglais ; Carré sur l'écran d'accueil change la langue).

## En bref

| 🧹 Propre | 🛡️ Sûr | 🎮 Sur ta télé ou dans un navigateur |
|---|---|---|
| Vignettes, applications et jeux sont retirés par Sony lui-même – pas de vignettes vides, pas de reconstruction de la base de données | Les points d'entrée du jailbreak et les jeux PS4 sont protégés. Rien n'est supprimé avant ta confirmation | Sa propre vignette sur l'écran d'accueil, commandée à la manette – ou dans un navigateur sur ton téléphone ou ton PC. L'ELF n'a besoin ni de FTP ni de clé USB |
| **📦 Un bloc par application** | **🧪 Mode test** | **📱 Ton avis directement depuis l'application** |
| La vignette en haut, tout ce qui lui appartient en dessous – attribué seulement avec des preuves, rien n'est jamais deviné | L'application démarre en mode test : elle montre tout comme pour une vraie suppression et ne supprime rien tant que tu ne le désactives pas | Envoyé directement par la PS5 avec internet, sinon par code QR sur ton téléphone – pas de compte, pas de mot de passe |

<details>
<summary><b>📋 Toutes les fonctions en détail</b> (clique pour déplier)</summary>

<br>

**🎮 Commande**

- Commande à la DualSense sur ta télé ou dans un navigateur sur ton téléphone ou ton PC (réseau domestique, sans connexion)
- Tableau de bord avec modèle, firmware, points d'entrée du jailbreak, appairage du lecteur et espace libre
- Taille de chaque entrée affichée dans la liste
- En option comme application avec sa propre vignette dans Multimédia (avec ShadowMount+) – il suffit de toucher la vignette : l'application apporte l'ELF et le lance elle-même, il n'y a toujours qu'une seule vignette
- Désinstaller dans l'application (Options) retire PS5 Cleanup avec sa vignette, l'application et les journaux sur la console – les journaux sur la clé USB restent
- Anglais, allemand, espagnol, portugais, français et italien – Carré sur l'écran d'accueil change la langue
- Journal à tout moment dans les Options (« Enregistrer le journal »), aussi enregistré tout seul comme fichier lors de la suppression
- Comme source à part dans le Payload Manager : Settings → Manage Sources → Add Source, puis `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json` – les nouvelles versions y arrivent toutes seules (idée et modèle : Strongt1me)

**🧹 Suppression propre**

- Un seul passage suffit – avant de supprimer, les programmes chargés en arrière-plan sont fermés ; le jailbreak, nanoDNS, le Payload Manager et les serveurs FTP continuent de tourner, sauf si justement eux sont choisis pour la suppression
- Vignettes retirées par le service de désinstallation de Sony, captures d'écran et vidéos par le service de suppression de Sony, sauvegardes avec leur entrée dans la liste des sauvegardes
- Chaque jeu et chaque fichier du M.2 listé séparément (les dossiers restent)
- Jeux ShadowMount : vignette seule ou jeu + vignette, ShadowMount+ est d'abord arrêté proprement
- Playden : des jeux Steam isolés peuvent être retirés seuls – fichiers du jeu, vignette et entrée dans la liste de jeux de Playden en un passage, Playden lui-même reste installé. Les jeux qui ne restent que dans la liste de Playden en sont retirés. Leurs sauvegardes sont affichées avec image et nom dans Sauvegardes, même pour des jeux déjà partis. Les données de Playden lui-même sont en rouge. Playden doit être fermé pour cela
- À la fin : écran de résultat avec chaque entrée – s'il reste quelque chose, la raison s'affiche juste en dessous ; ensuite redémarrer (recommandé) ou quitter

**🔎 Reconnaître et attribuer**

- Un bloc par application et par jeu (la vignette en haut, tout ce qui lui appartient en dessous, attribué seulement avec des preuves – identifiant, nom ou le programme de l'application lui-même)
- Noms lisibles et images de vignettes dans 7 zones, jeux (PS5, PS4 et ISO PS3) avec mise à jour et chaque DLC sélectionnables séparément
- Applications homebrew inconnues : leurs dossiers sont trouvés à partir de leurs fichiers de programme – ce qui n'est que supposé n'est jamais coché automatiquement

**🛡️ Sécurité**

- Détection et protection du jailbreak (YouTube/Y2JB, Netflix 'N Hack, jeux Lua, jailbreak par sauvegarde PS2, PS5 LiteJB, jailbreak WebKit hors ligne)
- Analyser et cocher ne supprime rien – rien n'est supprimé avant ta confirmation (Choisir moi-même : maintenir ✕ 2 secondes, Tout nettoyer : taper `SUPPRIMER`)
- Mode test au démarrage : tout regarder, ne rien supprimer – à désactiver dans les Options

</details>

## Prérequis

- PS5 jailbreakée avec un chargeur de payloads ou le Payload Manager
- Pour l'ELF : pas besoin de PC, de FTP ni de clé USB
- Pour la commande par navigateur : un téléphone ou un PC dans le même réseau domestique que la PS5
- Seulement pour l'application (facultatif) : ShadowMount+, et copier une fois le dossier de l'application sur la PS5 par FTP ou avec un gestionnaire de fichiers

## Mode d'emploi

1. **Démarrer – deux façons :**
   - **ELF :** charge ton jailbreak, lance `ps5cleanup_v1.8.elf` depuis les [releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) avec ton chargeur de payloads ou le Payload Manager.
   - **Application (facultatif) :** copie le dossier `PSCL00001` de `PS5Cleanup_App_1.8.zip` dans `/data/homebrew/` sur ta PS5. ShadowMount+ ajoute la vignette dans Multimédia – ensuite, il suffit de toucher la vignette. Pour mettre à jour, charge une fois l'ELF plus récent depuis le dossier principal d'une clé USB ou par le Payload Manager – l'application se met à jour toute seule.

   Le journal va sur une clé USB branchée, sinon sur la PS5 (dossier `/data/PS5-Cleanup-Logs`). Pour utiliser plutôt ton téléphone ou ton PC, ouvre dans un navigateur l'adresse affichée en bas de l'écran d'accueil.
2. *Analyser* et regarder ce qui a été trouvé. L'application est en **mode test** et ne supprime rien. Si la liste est bonne, désactive le mode test dans les Options.
3. ✕ = *Choisir moi-même* : coche des entrées, □ = Continuer vers la suppression, maintiens ✕ 2 secondes pour confirmer – ou △ = *Tout nettoyer* : choisis les stockages, tape `SUPPRIMER`.
4. À la fin, l'écran de résultat montre chaque entrée, et ce qui reste avec la raison. Ensuite ✕ *Redémarrer* (recommandé) ou ○ *Quitter* – la demande d'avis facultative vient d'abord. Puis lance ton jailbreak comme d'habitude.

**Plus simple avec le Payload Manager :** PS5 Cleanup y est disponible comme source à part – pas besoin de télécharger l'ELF et de le copier toi-même. Dans le Payload Manager, va dans Settings → Manage Sources → Add Source et saisis cette adresse :  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup apparaît alors dans la liste avec son icône et peut être lancé tout de suite. Les nouvelles versions sont proposées toutes seules à la prochaine actualisation des sources. Si tu obtiens « URL unreachable », la résolution de noms manque sur la PS5, en général parce que nanoDNS ne tourne pas.

**À propos de l'application :** copie-la par FTP ou avec un gestionnaire de fichiers. L'application apporte l'ELF et le lance elle-même par le chargeur d'ELF du jailbreak (port 9021). Si le chargeur ne répond pas, la vignette affiche « PS5 Cleanup non démarré » – charge alors l'ELF toi-même comme d'habitude, l'application continue toute seule.

> [!WARNING]
> **Pas de « Reconstruire la base de données » :** la reconstruction de Sony (mode sans échec) supprime les jeux que tu as installés toi-même à partir de **fichiers PKG (PS4 et PS5)** – il faut les réinstaller ensuite. Avec PS5 Cleanup, elle n'est pas nécessaire. Ne choisis **jamais** « Réinitialiser la PS5 » ni « Réinstaller le logiciel système ».
>
> **Meilleur résultat :** redémarre la PS5, charge seulement ton jailbreak et lance PS5 Cleanup – sans ShadowMount, Kraken Mount ni autres payloads de ton autoloader. Si ShadowMount ne s'arrête pas à temps, tout ce qui concerne ShadowMount reste intact par sécurité – ce n'est pas une erreur, redémarre et supprime à nouveau.

Guide complet : [LISEZMOI.txt](docs/LISEZMOI.txt)

<details>
<summary><b>✨ Nouveautés de la 1.8 – anciens jeux bloqués nettoyés, jeux ouverts fermés avant, les backports partent avec leur jeu</b> (clique pour déplier)</summary>

<br>

- **Nouveau :** un jeu ou une app encore ouvert est fermé avant d'être supprimé ; une mise à jour système téléchargée est détectée (PS5 Cleanup avertit et indique la façon de Sony de la supprimer) ; les restes sans nom reçoivent leur nom depuis la liste officielle des jeux ou les catalogues de ProsperoStore et JobeesLair ; l'encadré « Nouveau dans … » arrive à jour depuis le serveur; les fichiers de programme qu'une app dépose ailleurs apparaissent avec cette app.
- **Amélioré :** le navigateur ressemble à la TV ; les anciens restes indiquent depuis quand ils sont là ; nexHEN et HyperHEN continuent de tourner pendant la suppression ; la liste de démarrage de l'autoloader est sous Autres ; si ShadowMount ne s'arrête pas à temps, la fin dit clairement que ce n'est pas une erreur et ce qu'il faut faire (#1468) ; avec ps4mount, le journal dit étape par étape quoi faire quand PS5 Cleanup tourne comme application (#1637) ; la lecture des programmes s'arrête après 60 secondes sur un stockage lent (#1391); la raison de ce qui reste est affichée en entier à l'entrée ; klogsrv continue de tourner pendant la suppression.
- **Corrigé :** arrêt brutal de la PS5 en quittant l'ELF, en y revenant puis en la quittant à nouveau (depuis la 1.1) ; d'anciens jeux notés comme achat dans un autre jeu restaient bloqués (#1443) ; un backport restait après la suppression de son jeu – maintenant il part avec son jeu ; des dossiers avec des fichiers de mise à jour restants comptaient comme jeu ; des dossiers d'outils et de collection étaient parfois attribués à un jeu (#1363, #1372) ; avec un dossier de jeu vide laissé par Sony, PS5 Cleanup n'attend plus 5 minutes par jeu (#1498, #1277) ; des jeux PS4 et PS5 dont le numéro figurait aussi dans la table de contenu additionnel de Sony restaient – maintenant la vignette est retirée (#1585, #1670); une vignette restait avec « le jeu est en cours » alors que le jeu était fermé (#1736) ; une boutique restait avec « Device busy » quand PS5 Cleanup tournait comme application (#1630, #1647, #1368).

[Tous les changements de la 1.8](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v1.8)

</details>

Versions précédentes : [toutes les releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

## Compatibilité

D'après les retours des utilisateurs, PS5 Cleanup fonctionne sur PS5, PS5 Slim et PS5 Pro avec les firmwares 4.03 à 13.60. Il est développé et testé sur une PS5 Pro (CFI-7021) avec le firmware 12.00 et sur une deuxième PS5 Pro (CFI-7121) avec le firmware 13.60. Tu peux indiquer ta console et ton firmware sous [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Dépannage

| Ce qui se passe | Ce qui aide |
|---|---|
| La vignette affiche « PS5 Cleanup non démarré » | Le chargeur d'ELF du jailbreak (port 9021) ne répond pas. Recharge le jailbreak ou charge `ps5cleanup_v1.8.elf` toi-même – l'application s'y connecte alors toute seule. |
| Le Payload Manager affiche « URL unreachable » | La résolution de noms manque sur la PS5, en général parce que nanoDNS ne tourne pas. |
| Une entrée reste parce qu'elle est « en cours d'utilisation » | Un jeu ou un programme tient encore les données, souvent un jeu en pause. Redémarre la PS5 et supprime à nouveau l'entrée. |
| Les jeux Playden ne peuvent pas être supprimés | Playden doit être fermé pour cela. |
| La page du navigateur ne s'ouvre pas | L'adresse est affichée en bas de l'écran d'accueil de PS5 Cleanup (en général le port 9100, sinon le suivant libre jusqu'à 9109). Ton téléphone ou ton PC doit être dans le même réseau domestique. |
| Certaines entrées restent « par sécurité, car ShadowMount était encore actif » | ShadowMount ne s'est pas arrêté à temps – ce n'est pas une erreur. Redémarre la PS5, ne charge pas ShadowMount (ni Kraken Mount), supprime à nouveau. |
| Autre chose n'a pas marché | Envoie ton avis avec 👎 à la fin – le journal me montre ce qui s'est passé. Ou ouvre une [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## Ce que le programme ne touche pas

Le logiciel système, l'appairage du lecteur de disque, le compte utilisateur, l'activation et les vraies licences, les applications système de Sony. Rien n'est installé ni réinitialisé. L'application PS5 ne modifie les bases de données de Sony que de façon ciblée : les entrées des sauvegardes supprimées, les informations d'extensions cassées d'un jeu que tu supprimes, et les vignettes qu'un outil a inscrites directement dans la liste d'applications de Sony et que tu choisis de supprimer. Chacune de ces modifications est d'abord vérifiée et faite entièrement ou pas du tout.

## Vie privée

PS5 Cleanup ne garde rien sur la PS5 sauf sa propre vignette (et l'application, si tu la copies) et ses **journaux** (clé USB, sinon sur la PS5) – pas de réglages, pas de listes, rien de mémorisé entre deux démarrages. « Désinstaller » dans l'application (avec l'ELF seul, « Retirer » à la fin de la suppression) retire tout cela ; les journaux sur la clé USB restent.

<details>
<summary><b>Ce qui passe par le réseau</b> (clique pour déplier)</summary>

<br>

- **Avis de mise à jour :** au démarrage, PS5 Cleanup demande une fois à GitHub (`api.github.com`) quelle est la dernière version. Seule cette demande est envoyée – comme pour n'importe quel site web, GitHub voit l'adresse internet. Sans internet, il ne se passe rien.
- **Obtenir la mise à jour :** seulement si tu le choisis dans les Options. PS5 Cleanup télécharge alors la nouvelle version depuis GitHub et vérifie la taille, la somme de contrôle et que c'est bien PS5 Cleanup avant de l'enregistrer. Elle n'est pas lancée automatiquement ; si quelque chose tourne mal, l'ancienne version reste inchangée.
- **Commande par navigateur :** la page vient de la PS5 elle-même et ne répond qu'aux appareils du réseau domestique. Rien ne part sur internet ; rien ne reste dans le navigateur sauf les images des vignettes dans son cache (10 minutes au plus). Une fois PS5 Cleanup fermé, la page disparaît aussi.
- **Ton avis :** voir [Ton avis](#ton-avis) – rien ne part sans ton envoi.

</details>

## Ton avis

**Directement depuis l'application :** à la fin (avant le redémarrage ou la sortie) et dans les Options sous « Donner mon avis », PS5 Cleanup demande brièvement si tout a fonctionné – facultatif, tu peux toujours continuer sans retour. Avec internet, la PS5 l'envoie directement ; sans internet, elle affiche un code QR pour ton téléphone – pas de compte, pas de PC.

<details>
<summary><b>Ce que contient ton avis</b> (clique pour déplier)</summary>

<br>

Il contient la version, l'édition (application, ELF ou navigateur), la langue système (seulement le code), l'horodatage de compilation, le numéro de modèle, le firmware, l'appairage du lecteur, les points d'entrée du jailbreak, les stockages connectés, ShadowMount, des chiffres par zone, en cas d'erreur de courts codes d'erreur (étape, type d'entrée, emplacement, code), ta réponse et – si tu veux – une courte note. **Jamais inclus : comptes, mots de passe, adresses IP et MAC, numéro de série.** L'essentiel est affiché à droite de l'écran ; rien ne part avant que tu choisisses d'envoyer.

**Avec internet**, la PS5 envoie aussi le **journal nettoyé** (adresses IP, e-mail et MAC, numéros de série et ID utilisateur retirés). Il contient des noms de jeux et d'applications et des chemins de dossiers de ta console – pour qu'une erreur puisse être retracée. **Sans internet**, le code QR ne contient que les informations et les chiffres, pas de journal ; rien n'est enregistré avant que tu envoies depuis ton téléphone. Comme pour toute visite de site web, le serveur voit brièvement l'adresse internet – elle n'est pas enregistrée. La page tourne sur Cloudflare à l'adresse `feedback.ps5cleanup.workers.dev` ([avis de confidentialité](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en)). Sur demande, ton avis est supprimé : ouvre une issue sur [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) et indique son numéro, affiché après l'envoi (ou à peu près l'heure et le modèle).

</details>

Plus de détails : par les [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues), les [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (modèle, firmware et résultat sous [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) ou sur psxtools.de – idéalement avec le **journal**. Cela fonctionne aussi sans rien supprimer : dans les Options, « Enregistrer le journal » l'enregistre sur la clé USB – même en mode test.

<a name="community-fr"></a>
### 🗳️ Communauté PS5 Cleanup – ton avis compte !

**Quelle PS5 as-tu ?** Aide-moi à améliorer PS5 Cleanup sur les différents modèles de console et versions de firmware !

[**🗳️ Voter au sondage**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Rejoindre les discussions**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Signaler la compatibilité**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licence et remerciements

L'application PS5 (`1.8/`, `ps5cleanup_v1.8.elf`, `PS5Cleanup_App_1.8.zip`) est sous GPL-3.0 ou ultérieure (c) 2026 da_Chris86 ; le code de l'ancienne version Windows est sous MIT – texte de la licence : [LICENSE](LICENSE), composants de tiers : [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

Merci à [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), aux créateurs de ShadowMountPlus et PS5Upload et à [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (bibliothèque de codes QR).

Merci à tous ceux qui aident avec des journaux et des retours – et pour votre confiance en PS5 Cleanup.

Développé par da_Chris86 avec Claude (Anthropic). Revue de code indépendante : Claude Code. Idée, exigences et tests sur la vraie console par da_Chris86.

**Utilisation à tes propres risques – ce qui est supprimé est perdu pour de bon.** Sauvegarde d'abord tes sauvegardes de jeu, images, vidéos et tout ce qui compte pour toi. Projet communautaire non officiel, sans lien avec Sony. PlayStation et PS5 sont des marques de Sony Interactive Entertainment Inc.
