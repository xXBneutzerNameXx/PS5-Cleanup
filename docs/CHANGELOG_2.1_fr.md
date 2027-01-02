# PS5 Cleanup 2.1 – Toutes les modifications

Uniquement des corrections, pas de nouvelles fonctions.

**Corrigé**
- **Jeux de ta bibliothèque :** si tu avais déjà désinstallé un jeu qui t'appartient, il apparaissait parfois encore comme jeu et ses restes ne pouvaient pas être supprimés. Maintenant, seuls les restes partent. Le jeu reste dans ta bibliothèque (#3640, #3643, #4215).
- **Vignettes sans jeu :** si la PS5 refuse de les retirer, PS5 Cleanup peut maintenant aussi retirer les vignettes des jeux PS5 que tu possèdes.
- **Bons noms :** les sauvegardes et les restes de jeux supprimés portent maintenant le même nom que dans ta bibliothèque, et non plus « RebelSettings » par exemple (#3646).
- **Grands lecteurs USB :** les dossiers contenant des milliers et des milliers de fichiers sont analysés plus vite (#2982, #2999, #3668). Même avec une grande sauvegarde sur le lecteur, les tailles sont maintenant calculées en quelques secondes au lieu de plusieurs minutes.
- **Trophées PS4 :** la sauvegarde, la suppression et la restauration fonctionnent maintenant aussi quand les compteurs de la PS5 ne correspondent pas à sa propre liste (#3431, #3590, #3591, #3647, #3794, #3862). Ce que tu coches revient, même si la PS5 a déjà des trophées pour ce jeu. Cela fonctionne dans n'importe quel ordre, aussi mélangés avec des trophées PS5 et après les avoir tous supprimés. L'aperçu de tes trophées PS4 n'est plus un élément à part dans la liste : PS5 Cleanup le garde à jour lors de la suppression et de la restauration. S'il est déjà endommagé, PS5 Cleanup demande après l'analyse s'il doit le réparer. Les trophées eux-mêmes ne sont pas modifiés.
- **Des restes ne partaient pas** quand la base de données de Sony contenait de la place inutilisée. Ils partent maintenant (#3674).
- **Les grandes sauvegardes,** avec bien plus de mille images et vidéos, s'arrêtaient en route parce que la mémoire était pleine. Maintenant, elles vont jusqu'au bout (#3853).
- **Des vidéos restaient** alors que la PS5 avait accepté la suppression. PS5 Cleanup supprime maintenant lui-même ces vidéos ensuite (#3818, #3820).
- **Des vignettes et des applis restaient** si la PS5 répondait une fois lentement (#3735), si la base de données de Sony citait le jeu à un endroit de plus (#3224, #3870) ou si le dossier de l'appli avait déjà disparu (#2323, #2959). Maintenant, elles partent.
- **Le dossier « _tmp_sdmemory » à côté de tes données sauvegardées** ne pouvait pas être supprimé. Maintenant, il part tant qu'aucun jeu ni aucune autre appli n'est ouvert (#4208).
- **Jeux via ps4mount :** PS5 Cleanup attend maintenant assez longtemps que ps4mount se ferme (#3473, #3916). Quand PS5 Cleanup était ouvert en tant qu'app, ps4mount ne se fermait jamais et les jeux restaient. Maintenant, cela fonctionne (#3752, #4091).
- **Service de Sony occupé :** pendant qu'un autre programme enregistre des jeux, par exemple Kraken Mount, la PS5 ne répond pas pendant environ 20 secondes. PS5 Cleanup attend maintenant au lieu d'abandonner (#2743, #3735, #4044).
- **Jeux masqués :** PS4Mount et Home Screen Manager masquent parfois tes jeux installés pendant quelques secondes. PS5 Cleanup attend maintenant leur retour et ne supprime rien entre-temps.
- **Kraken Mount :** quand tu le supprimes, ses petits fichiers de notes sur tes jeux installés sont maintenant supprimés aussi. Jusqu'ici, ils restaient et ne pouvaient être supprimés qu'avec le jeu.
- **Moins de restes :** si un seul fichier ne peut pas être supprimé, seuls ce fichier et les dossiers qui le contiennent restent. Tout le reste est supprimé. Si tu as coché des jeux sur le stockage étendu, le M.2 ou l'USB, ils sont maintenant aussi supprimés quand un autre programme a monté des jeux. « Tout nettoyer » ne touche toujours pas au M.2, sauf si tu l'ajoutes expressément. Les programmes en arrière-plan ont plus de temps pour se fermer.
- **Playden :** les jeux de GOG, Epic et EA ainsi que les jeux importés peuvent maintenant être supprimés comme les jeux Steam. Si Playden ne répond pas tout de suite, PS5 Cleanup redemande au lieu d'abandonner.
- **Très nombreux éléments :** PS5 Cleanup a maintenant besoin de bien moins de mémoire, même si tu supprimes un très grand nombre d'images et de vidéos à la fois ou si la page « Supprimer définitivement ? » reste longtemps ouverte (#3792, #3795).
- **Sauvegarde d'images et de vidéos :** si le compte d'une capture ne peut pas être déterminé, elle compte maintenant comme non sauvegardée. Avant, il était écrit « sauvegardée », mais elle ne pouvait pas être récupérée.
- **Comparaison après la suppression :** les captures supprimées sont maintenant comptées (#3600). Elle n'est plus indiquée comme possible en partie seulement quand le dossier vide de la dernière appli part aussi.
- **Après la récupération d'une appli,** ses données n'indiquent plus « plus sur la console ».

**Plus clair**
- **« Tout nettoyer »** dit maintenant directement sur le bouton que tes jeux sont aussi supprimés.
- **Tes propres jeux et sauvegardes :** si un dossier contient des sauvegardes ou des jeux que toi seul possèdes, il indique maintenant « disparaît pour de bon », par exemple avec RPCS3, ProsperoEden ou dans le dossier d'importation de Playden. Jusqu'ici, il indiquait parfois « configurer à nouveau » ou « télécharger à nouveau ». Ces dossiers ne sont supprimés que si tu les coches un par un ou si tu nettoies tout, et la dernière question avant la suppression les nomme.
- **Laissé tel quel volontairement :** si quelque chose sur la PS5 diffère de ce que PS5 Cleanup connaît, il n'y touche pas. C'est maintenant dit clairement et ne ressemble plus à une erreur.
- **Jeu encore ouvert ou ShadowMount encore actif :** ces entrées figurent maintenant dans la liste comme « inchangé » et non plus comme « erreur ».
- **Mémoire faible :** si PS5 Cleanup s'arrête pour cela pendant une sauvegarde ou une récupération, il dit maintenant pourquoi et ce qui aide. Si la mémoire manque pendant la suppression, la base de données de Sony n'est jamais modifiée à moitié.
- **Traductions :** des formulations trompeuses ont été améliorées dans huit langues.
- **Journal :** il donne la raison de chaque refus. Je trouve ainsi les erreurs plus vite. Il montre aussi, dès la fin de la recherche, ce qui pourrait poser problème plus tard. Si tu réponds « Non » dans le retour, la liste de tout ce que PS5 Cleanup a trouvé est maintenant envoyée avec.
