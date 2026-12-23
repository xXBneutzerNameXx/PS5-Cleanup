# PS5 Cleanup 1.9 – Tous les changements


**Sauvegarde et restauration**
- **Une page, deux onglets :** la sauvegarde et la restauration ressemblent à la liste du nettoyage – avec les images des vignettes, un bloc par jeu ou appli et des coches. Le pavé tactile ouvre la page sur presque tous les écrans (pas pendant l’analyse ou la suppression ni sur la page de résultats) et change d’onglet ; □ coche ou décoche tout dans l’onglet. Rien n’est coché à l’ouverture.
- **Ce qui est sauvegardé :** données sauvegardées, trophées (PS4 et PS5), images et vidéos, applis et homebrews avec leurs données – y compris les homebrews que la PS5 range dans Jeux (comme dossier du programme) et les vignettes d’outils. Les jeux eux-mêmes, les caches, les fichiers de verrouillage et PS5 Cleanup lui-même ne sont pas sauvegardés ; l’entrée du jailbreak seulement si tu la coches.
- **Où :** dans le dossier `PS5-Cleanup-Sicherung` du lecteur USB ou du M.2, séparé par console ; si les deux sont là, PS5 Cleanup demande. La sauvegarde est rangée dans des archives en parties de moins de 4 Go – cela marche aussi en FAT32. Le stockage étendu n’est pas une destination ; sans lecteur USB ni M.2, une indication s’affiche au lieu d’une page vide.
- **Seulement ce qui a changé :** ce qui est déjà sauvegardé n’est pas recopié. Le bouton montre à l’avance ce qui va se passer (par ex. 13 éléments · 2,1 Go) ainsi que l’espace libre – ou qu’il ne suffit pas.
- **Données sauvegardées avec « État précédent » :** pour les données sauvegardées, la sauvegarde garde aussi l’état précédent. Lors de la restauration, → bascule entre l’état le plus récent et l’état précédent.
- **Progression :** une page à part avec pourcentage, Go, vitesse et temps restant. L’annulation est immédiate, même au milieu d’un gros fichier.
- **Restauration :** ce qui manque est ajouté, ce qui diffère est remplacé (ce que tu coches) ; ce qui est plus récent sur la PS5 seulement après confirmation, les trophées existants jamais. L’en-tête d’un bloc indique l’état de la sauvegarde et combien de parties manquent ou diffèrent. Après « Tout nettoyer », la page s’ouvre directement sur la restauration.
- **Réinscrit :** PS5 Cleanup réinscrit les données sauvegardées et captures restaurées dans les listes de Sony – elles réapparaissent avec leur jeu et dans la galerie multimédia. Les applis sont réinstallées via l’installateur de Sony, les vignettes d’outils sont réinscrites.
- **Avec les images des vignettes :** à la restauration, les trophées, images et vidéos affichent aussi l’image de la vignette de leur jeu – pour les jeux supprimés via les sauvegardes ou captures du même jeu dans la sauvegarde. S’il manque l’image d’une appli sur la PS5, elle vient de la sauvegarde.
- **Restauration des trophées :** les jeux PS4 sont réinscrits dans les totaux de trophées du compte. Des totaux existants sont complétés, jamais remplacés – seuls des totaux vides, que la PS5 a créés elle-même après la suppression, sont remplacés par ceux de la sauvegarde. Les trophées PS5 ne reviennent qu’avec leur liste. Si quelque chose ne concorde pas, tout reste comme avant.
- **Après la restauration,** PS5 Cleanup demande si la PS5 doit redémarrer maintenant ou plus tard.
- **Sûr même en cas de problème :** PS5 Cleanup reconnaît la fois suivante une sauvegarde ou une restauration interrompue ; ce qui a été restauré à moitié reste marqué et la sauvegarde précédente est conservée. Si le disque est débranché ou si la PS5 se met en veille, la page dit ce qui s’est passé et quoi faire. Quand la mémoire devient juste, PS5 Cleanup s’arrête proprement. Pendant la sauvegarde et la restauration, PS5 Cleanup garde la PS5 éveillée – en ELF comme en appli.
- **La sauvegarde est protégée :** « Tout nettoyer » ne la supprime jamais ; elle est verrouillée dans la liste. On ne peut la supprimer qu’avec « Supprimer la sauvegarde » dans les Options – sur le lecteur USB et le M.2, après ta confirmation et seulement s’il existe une sauvegarde.
- **Sauvegarde d’une version plus récente :** si une sauvegarde a été faite par une version plus récente de PS5 Cleanup, PS5 Cleanup te dit de mettre à jour d’abord et laisse la sauvegarde inchangée.
- **En mode test,** rien n’est restauré. Dans le journal envoyé, l’identifiant de la console est masqué.
- **Sauvegarde et restauration dans le navigateur :** la liste défile maintenant avec la molette de la souris et la barre de défilement.

**Trophées**
- **Trophées PS4 – l’aperçu ne se chargeait plus :** jusqu’à la 1.8 incluse, supprimer des trophées PS4 pouvait endommager l’aperçu des trophées de la PS5 (chargement impossible), et un jeu PS4 pouvait se figer au démarrage – les totaux de trophées du compte listaient encore le jeu. La 1.9 retire un seul jeu PS4 des totaux de trophées lors de la suppression et soustrait ses trophées, même si certains ont été obtenus ; si quelque chose ne concorde pas, PS5 Cleanup ne change rien. La liste d’un jeu PS4 avec progression ne part qu’avec la progression.
- **Indications selon le jeu et l’état des trophées :** si un jeu PS4 peut partir seul ou seulement avec tous les trophées PS4 du compte, l’encadré l’indique maintenant pour ce compte. Pour les listes de trophées, il dit si le jeu est encore là et si la liste peut partir seule ou seulement avec ta progression ; la liste d’un jeu PS4 installé reste tant que le jeu est là.
- **Les trophées PS4 d’un compte vont ensemble :** si tu coches les totaux de trophées, la progression de tous les jeux PS4 de ce compte est cochée aussi ; le dernier jeu PS4 d’un compte ne part qu’avec les totaux de trophées.
- **Trophées PS5 :** si la liste d’un jeu PS5 était supprimée sans sa progression, la PS5 ne pouvait plus charger aucun trophée. La liste ne part maintenant qu’avec la progression.
- **Les trophées d’un jeu sur le stockage étendu** appartiennent maintenant à ce jeu.
- **Arrêt au milieu des trophées PS4 d’un compte :** les parties restantes de ce compte sont quand même supprimées jusqu’au bout, pour que rien ne reste à moitié.

**Nouveau**
- **Arabe, russe, polonais, turc :** les textes à la télé, dans l'appli et dans le navigateur ; le journal reste en anglais. La police contient maintenant le cyrillique ; les lettres arabes sont liées et écrites de droite à gauche (#1709, #1638, #1961).
- **Dossiers de collection découpés :** des dossiers comme `games`, `saves`, `roms` ou `backups` dans le dossier de données d'un programme sont découpés en leurs éléments. Ce qui appartient clairement à un seul élément, comme sa copie dans le cloud, part avec lui. Ce qui pourrait appartenir à plusieurs éléments, ainsi que les dossiers de collection avec des liens ou un très grand nombre d'éléments, restent avec le programme, par sécurité.
- **Attribution grâce aux retours :** les noms qui apparaissaient souvent sous « Autres » dans les journaux envoyés appartiennent maintenant à leur programme – reconnus grâce aux fichiers du programme eux-mêmes.
- **Reconnu grâce au dossier lui-même :** si un programme laisse des traces reconnaissables dans son dossier, PS5 Cleanup lui attribue le dossier – même sans le fichier du programme.
- **« Tout nettoyer »** ne propose plus que le M.2 comme disque en plus ; le stockage étendu et les lecteurs USB restent toujours intacts.
- **« Tout nettoyer » et jeux sur le stockage étendu :** les jeux eux-mêmes restent. Leurs infos et images de vignette sur le SSD interne partent maintenant aussi – PS5 Cleanup le signale ; sans PSN, l’image de la vignette peut ensuite manquer.
- **Cache d'images de la boutique et infos sur les jeux des lecteurs USB :** un avertissement quand tu les coches un par un – sans PSN, des images de vignettes peuvent manquer ensuite (GitHub #9).
- **Nouvelles icônes des rubriques** dans la vue d'ensemble.
- **Total au-dessus de la liste :** chaque liste affiche au-dessus le total de son onglet.
- **PS5NAS** (`/data/ps5share`) appartient à sa vignette ; la ligne nomme le coffre à mots de passe.

**Amélioré**
- **Journal pour le dépannage :** le journal note maintenant aussi chaque question avec la réponse choisie, ce qui n’a pas pu être lu pendant l’analyse (avec la réponse de la PS5), les droits au démarrage et, pour la sauvegarde et la restauration, chaque entrée choisie avec son état – les problèmes peuvent ainsi être retracés sans redemander.
- **Journal :** un firmware plus récent que 13.60 y est indiqué explicitement ; si tout n’a pas pu être lu, le premier fichier concerné est cité avec la raison ; les fichiers de la zone système qui ne sont pas d’origine sont listés.
- **Analyse plus rapide :** avec un lecteur USB branché, PS5 Cleanup garde une liste de notes des fichiers programme déjà lus et ne relit que ceux qui ont changé ; les tailles sont comptées avec plusieurs threads. La vue d'ensemble s'affiche une fois les tailles comptées (au plus 30 s – le reste est compté en arrière-plan).
- **Jeux sur le stockage étendu :** leurs infos de vignette sur le SSD interne apparaissent maintenant dans le bloc du jeu.
- **Images et vidéos sans l'appli :** le service de Sony ne les supprime que dans une appli. Si l’appli est fermée (contrôle dans le navigateur ou seulement l’ELF), PS5 Cleanup l’ouvre maintenant lui-même puis supprime. S’il ne peut pas l’ouvrir, la page de résultats dit pourquoi et quoi faire.
- **Données sauvegardées d'un jeu ouvert :** elles ne peuvent pas être supprimées tant que leur jeu est ouvert (même en arrière-plan). La page de résultats le dit maintenant au lieu de demander le journal.
- **Jeu encore en partie présent :** si Sony supprime encore un gros jeu en arrière-plan, la page de résultats indique maintenant que ce n’est pas une erreur et qu’il faut revérifier dans quelques minutes (#2409).
- **Page de résultat :** les lignes avec des images et des vidéos s'affichent comme dans la liste (jeu et partie).
- **Encadré « Nouveau dans … » :** ne vient plus que du serveur et n'affiche donc jamais une ancienne version.
- **Journal après le mode repos :** si le lecteur USB a disparu un instant au réveil, le fichier journal est rouvert et continue.
- **Les titres dans toutes les langues** sont correctement écrits en majuscules (polonais, turc, russe), et les tailles de moins de 1 Ko sont traduites.
- **« PS5 Cleanup »** n'est plus jamais coupé sur deux lignes.
- **Polonais et russe :** les mots après les nombres prennent la bonne forme.
- **Navigateur :** les noms trop longs défilent dans la ligne sélectionnée comme sur la télé au lieu d’être coupés ; le pied de page rétrécit au lieu de glisser.
- **Plus de données attribuées :** les réglages de nexHEN et les icônes de sa boîte à outils forment un seul bloc ; les dossiers de données de Ghost Play, Ghost Launcher, WheelPad, SmashStation Ultimate, BarrelRollPS64, Mariachii, Disc Dumper, EarthRitu et d’autres appartiennent maintenant à leur appli.
- **Plus de données attribuées :** Super Odyssey (son propre jeu et le fichier de clés prod.keys – marqué en rouge, perdu définitivement après la suppression), Ghost VR (mods et connexion) et PS5 Volume Bridge appartiennent maintenant à leur appli.
- **Encore plus d’attributions :** Kodi (PS5MC) avec extensions et médiathèque – marqué en rouge –, garlic-worker, VIVR et ps5-mvfg, PKG Folderizer, PS5Upload, trophies360 et d’autres.
- **Jeu présent seulement dans la base d’applis de Sony :** si un jeu n’y figurait plus que là et que son groupe de jeu citait une version non installée, tout restait. La 1.9 retire une telle entrée quand plus aucun utilisateur ne l’a (#2181).
- **Applis dans des dossiers avec un numéro de version dans le nom**, comme Home Screen Manager ou PS5 PC Game Launcher, appartiennent maintenant à leur vignette au lieu de « Autres » (#2514).
- **Très nombreuses entrées :** au-delà de 3 000 entrées, l’affichage de l’appli manquait de mémoire et se reconnectait. La 1.9 obtient pour cela plus de mémoire du système (#2592).
- **Erreur de démarrage 0x80020008 :** PS5 Cleanup vérifie si l’interface tourne quand même, sinon réessaie une fois et indique la marche à suivre ; le code figure dans le journal.

**Corrigé**
- **Clé USB bloquée :** un fichier programme sur une clé USB lente ou défectueuse pouvait bloquer l'analyse pendant des minutes (#2031, #2162). Il compte maintenant comme illisible au bout de 20 s.
- **Mode repos pendant l'analyse :** ensuite, tout ce qui se trouvait sur le lecteur USB pouvait afficher 0 octet. Au réveil, PS5 Cleanup attend maintenant le lecteur jusqu'à 30 s et refait l'analyse ; s'il ne revient pas, le journal l'indique.
- **« Impossible d'ouvrir le clavier »** en appuyant sur △ dans le navigateur à « Tout nettoyer » avant d'avoir bien tapé SUPPRIMER. Maintenant, il demande seulement de taper le mot.
- **Un dossier de programme contenant un dossier de sauvegardes** avertissait de sauvegardes à son entrée de paramètres, alors que les sauvegardes étaient déjà une entrée à part.
- **Navigateur et télé :** quand un nom a besoin de trois lignes, le texte en dessous commence plus bas au lieu de le toucher.
- **Une appli dont l’identifiant commence par FAKE78** (comme Playmuth) apparaissait dans le bloc de Playden. Seules les applis qui appartiennent vraiment à Playden y figurent désormais.
- **Fichier avec des caractères de contrôle dans son nom :** si le dossier de données d’une appli contenait un tel fichier, PS5 Cleanup s’arrêtait par sécurité. La 1.9 le supprime avec le dossier de l’appli et indique la raison dans le journal (#2308).
- **Plantage au démarrage :** si kstuff venait tout juste d’être chargé, passer à l’appli pouvait faire planter la console. Dans ce cas, PS5 Cleanup attend maintenant jusqu’à 20 s.
- **Fausse licence oubliée :** si un jeu n’avait qu’une vignette ShadowMount et un fichier de jeu sur le SSD interne, sa fausse licence restait après « Tout nettoyer ». Elle part maintenant avec le fichier de jeu.
- **Restes après « Tout nettoyer » :** des données de Kraken Mount et un cache de homebrew restaient. PS5 Cleanup trouve maintenant les deux.
- **Le cache web de l’interface ELF** figurait dans Autres. Il appartient maintenant à PS5 Cleanup et est supprimé lors de la désinstallation.
- **Plantage rare de l’interface pendant l’affichage** (depuis la 1.4) corrigé.
