# PS5 Cleanup 2.0 – Tous les changements

**Firmware 14.xx**
- **Démarrage sur 14.00 à 14.42 :** là aussi, l'ELF affiche sa propre image sur la télé. Si l'appli est installée et que kstuff et ShadowMount+ tournent, elle ouvre l'appli à la place.
- **Sans kstuff**, un message clair dit ce qui manque. Dans le navigateur, tu peux quand même utiliser PS5 Cleanup.
- **Attente après kstuff :** sur 14.xx, PS5 Cleanup attend jusqu'à 55 s si kstuff vient d'être chargé. Sinon, la console peut planter.
- **ElNino** est reconnu comme jailbreak et affiché dans la barre d'état.
- **Les firmwares au-delà de 14.42** ne sont pas encore testés. PS5 Cleanup s'y contente d'analyser et de sauvegarder ; la suppression et la restauration arriveront avec une mise à jour.
- **Trophées PS4 sur 14.40 et 14.42 :** la suppression, la sauvegarde et la restauration y fonctionnent aussi (testé sur 14.42). L'aperçu des trophées de Sony continue de se charger.

**La nouvelle interface**
- **Pareil partout :** la télé, l'appli et le navigateur montrent les mêmes vignettes. Dans le navigateur, un clic change maintenant l'ordre.
- **Vignettes :** les noms longs prennent jusqu'à trois lignes, pour reconnaître chaque jeu tout de suite. Si cela ne suffit pas, le nom défile dans la vignette sélectionnée.
- **Vignette ouverte :** ce qui va ensemble forme une ligne, qui s'ouvre avec → et se referme avec ← – par exemple toutes les extensions ou tous les fichiers d'installation d'un jeu.
- **Carte d'infos :** à gauche, tu vois ce que contient la ligne sélectionnée et ce qui se passe après la suppression, avec les dossiers, l'origine (ShadowMount, Store, disque ou fPKG), l'identifiant et le compte.
- **Barre d'état :** le modèle, le firmware, tous les lecteurs avec leur espace libre, l'appairage du lecteur et le jailbreak sont toujours visibles.
- **Les programmes sans vignette** apparaissent un par un dans Médias, avec l'image du programme lui-même. Les programmes de la clé USB sont réunis dans une vignette.
- **Payload Manager :** ce qu'il a téléchargé se trouve dans sa vignette. Ce que tu as envoyé toi-même est une ligne à part, et PS5 Cleanup redemande avant de le supprimer.
- **Les copies de la base de données d'applis de Sony** qu'un programme comme ps5-db-restore a rangées dans un dossier apparaissent une par une avec leur date. Elles ne disparaissent donc pas par erreur avec un autre programme.
- **Les bons noms :** les données sauvegardées de jeux PS5 qui ne sont plus installés portent maintenant le nom de leur jeu. Avant, il n'y avait parfois que l'identifiant, voire le nom d'un autre jeu.
- **Plusieurs listes de trophées :** si un jeu en a plus d'une, comme DRIVECLUB et DRIVECLUB BIKES, chacune montre sa propre image.
- **Versions PS4 et PS5 :** si tu as les deux versions d'un jeu, elles sont indiquées – aussi pour leurs images et vidéos.
- **Fichiers d'installation :** PS5 Cleanup lit dans le fichier PKG s'il s'agit du jeu, d'une mise à jour ou d'une extension et l'affiche au bon endroit.
- **Les restes vont avec leur jeu :** dossiers de jeu vides, notes de synchronisation avec le cloud, réglages de partage et infos sur les jeux de disques USB étaient éparpillés dans « Autres ». Tu les trouves maintenant avec leur jeu. S'il ne reste rien d'autre d'un jeu, ses restes sont dans « Autres » sur une seule ligne.
- **Progression de l'analyse :** le pourcentage et le temps restant suivent le temps réel au lieu de sauter. Chaque lecteur montre maintenant sa propre progression, et un compteur montre combien de tailles sont déjà comptées.

**Sauvegarde et restauration**
- **Dossiers manquants :** si les dossiers des données sauvegardées ou des trophées manquent sur la PS5, PS5 Cleanup les crée maintenant. Avant, il fallait d'abord lancer le jeu une fois. Tes propres dossiers sur le SSD M.2 sont sauvegardés, mais, comme dans la 1.9, pas proposés à la restauration. Si tu en as besoin, recopie-les toi-même depuis le lecteur.
- **Tout ou rien :** des données sauvegardées, un jeu de trophées ou une capture reviennent en entier, ou tout reste comme avant. Même si tu annules en cours de route, rien ne reste à moitié.
- **Voir ce qui revient :** les captures qui ne sont plus sur la PS5 montrent leur miniature tirée de la sauvegarde. Les jeux et les listes de trophées prennent aussi leur image là.
- **Le bon compte :** les captures reviennent sur le compte auquel elles appartiennent. Si le compte d'une sauvegarde n'existe pas sur la console, rien de ce compte ne revient, et la page le dit. **Si un jour tu réinstalles quand même une PS5 :** fais aussi, avant, la sauvegarde de Sony et restaure-la en premier. Sans elle, ton compte reçoit un nouveau numéro interne, et PS5 Cleanup 2.0 ne peut pas restaurer les données de ce compte.
- **Nom et ID de compte dans la sauvegarde :** chaque compte est maintenant enregistré avec son nom et son ID de compte, aussi dans le format pour la lecture à distance. Après une nouvelle configuration, tu sais donc encore lequel appartenait à quel compte. PS5 Cleanup lit seulement l'ID de compte et ne le modifie jamais.
- **Mention d'une sauvegarde :** si exactement cet état est sauvegardé, il est indiqué lors de la suppression que tu peux le restaurer.
- **Les sauvegardes de la 1.9** restent utilisables. Pour les images et vidéos, tous les comptes de la sauvegarde doivent encore être sur la PS5. Si elle ne contient ni données sauvegardées ni trophées, ses images et vidéos ne reviennent pas – fais une nouvelle sauvegarde avec la 2.0.

**Confidentialité**
- **Journaux :** le numéro interne de ton compte et l'identifiant de ta console n'apparaissent plus dans le fichier journal. Le nom et l'ID de compte n'y ont jamais figuré.
- **Nom et ID de compte :** ils ne sont que sur ton écran et dans ta sauvegarde. Celui qui a ton lecteur peut les y lire.

**Amélioré**
- **Analyse plus rapide :** plusieurs lecteurs sont lus en même temps, et la plupart des fichiers de programme une seule fois.
- **Appli fermée via le menu PS :** PS5 Cleanup se termine alors correctement et repart du début la fois suivante au lieu de continuer là où il en était.
- **Les tailles** s'affichent maintenant aussi pour les lignes verrouillées.
- **Les retours** peuvent maintenant aussi être envoyés après une sauvegarde ou une restauration.
- **Les installations en cours** ne sont pas touchées.
- **Nouvelles applis reconnues**, par exemple Prospero Horizon, PartyLink et BuzzCast. Pour Prospero Horizon, les mondes Minecraft du profil principal apparaissent un par un.
- **Toujours gratuit :** les options affichent maintenant l'adresse de cette page. Ici, PS5 Cleanup est toujours gratuit. Si tu l'as payé quelque part, ce n'était pas nécessaire.

**Corrigé**
- **Un dossier illisible** bloquait jusqu'ici aussi tout le reste. Maintenant, seul ce dossier reste et le reste est supprimé (#3005).
- **Jeu ouvert et trophées :** les trophées pouvaient être supprimés alors que le jeu était encore ouvert, et les données sauvegardées restaient. Maintenant, le jeu est fermé avant.
- **Une vignette morte restait** parce que d'autres titres avaient les mêmes infos de paquet (#2910).
- **Jeux masqués :** si tu avais masqué un jeu dans la bibliothèque, une vignette morte restait après la suppression. Maintenant, elle disparaît.
- **Jeu ShadowMount en cours :** PS5 Cleanup le ferme maintenant avant d'arrêter ShadowMount. Si le jeu reste quand même monté, la page de résultat donne la vraie raison (#3200).
- **L'appli ne s'ouvrait pas sans kstuff**, et rien ne disait pourquoi. Maintenant, PS5 Cleanup le signale avant (#3122).
- **« Analyser à nouveau »** affichait encore un instant le pourcentage de la fois précédente.
- **Singulier et pluriel** des images et vidéos sont maintenant corrects dans toutes les langues (#2859).
- **Mémoire :** analyser plusieurs fois de suite prenait à chaque fois plus de mémoire. C'est fini.

Testé sur PS5 Pro avec les firmwares 12.00, 13.60, 14.23 et 14.42.
