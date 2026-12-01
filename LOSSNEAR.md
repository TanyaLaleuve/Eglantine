# Eglantine pour Lossnear

Ce dépôt est un fork d'[Eglantine-Community/Eglantine](https://github.com/Eglantine-Community/Eglantine), l'émulateur
Switch 2 de la lignée Eden, yuzu et Sudachi. Il est adapté à Lossnear, une console de jeu maison pour PC. Licence
GPL-3.0 (ou ultérieure), comme l'original.

## Les règles du fork

- **Les ajouts sont purement additifs.** On ne supprime rien de l'amont et on touche ses fichiers le moins possible.
  Un fork qui ajoute se rebase ; un fork qui supprime entre en conflit à chaque version.
- **Les branches** :
  - `nx2` et `nx2-experimental` sont des miroirs de l'amont et ne reçoivent aucun commit ;
  - `lossnear/fork` porte nos ajouts. Elle part d'une version quotidienne de l'amont (`daily-AAAAMMJJ`, faite sur
    `nx2-experimental`), aujourd'hui `daily-20261125` (67f3b57) ;
  - `essai/**` sert aux branches d'essai.
- **On ne pousse jamais d'étiquette ici**, et **les Actions sont coupées sur ce fork** (réglage du dépôt). Les
  workflows de l'amont publient une version quotidienne (`daily.yml`, `ci.yml`, `release.yml`) : ils ne doivent pas
  tourner ici.
- **Aucun jeu ne vient ici.** Ni `.nup`, ni clés, ni firmware.

## Les ajouts

### `LOSSNEAR_DATA_DIR` : un dossier de données par profil

Fichier : `src/common/fs/path_util.cpp` (`PathManagerImpl::Reinitialize`, partie Windows).

Lossnear lance l'émulateur avec cette variable, qui désigne le dossier de données du profil qui joue : clés,
`nand` (sauvegardes, comptes), configuration, caches, journaux. C'est l'équivalent du `--root-data-dir` de Ryujinx.
Elle passe avant le dossier portable `user\` et avant `%APPDATA%\eglantine`. Sans elle, rien ne change.

C'est une variable et non une option de la ligne de commande parce que le gestionnaire de chemins est construit au
tout début du démarrage, avant la lecture des options.

Pas encore écrit pour Linux et macOS : la variable n'y a pas d'effet.

### `LOSSNEAR_RECOMMENDED_SETTINGS=1` : les réglages recommandés, sans la question

Fichier : `src/yuzu/main_window.cpp` (`MainWindow::BootGame`).

Pour certains jeux (Ocarina of Time, Mario Kart World, Donkey Kong Bananza), Eglantine pose une question au
démarrage : appliquer ses réglages recommandés ? Lossnear ne montre jamais une fenêtre d'émulateur : avec cette
variable, les réglages recommandés du jeu sont appliqués, tous, pour ce démarrage, sans la question.

### `LOSSNEAR_NO_CLOSE_QUESTION=1` : fermer sans « Are you sure? »

Fichier : `src/yuzu/main_window.cpp` (`MainWindow::ConfirmClose`).

Quand le joueur quitte depuis le menu de Lossnear, Lossnear ferme la fenêtre de l'émulateur. Sans cette variable,
Eglantine demanderait une confirmation, et le jeu resterait ouvert derrière.

### `LOSSNEAR_VIRTUAL_PAD_PIPE=<tube>` : la manette virtuelle de Lossnear

Fichiers : `src/yuzu/lossnear_pad.cpp`, `src/yuzu/lossnear_pad.h`, `src/yuzu/main_window.cpp` (`BootGame`).

Lossnear calcule ce que fait le joueur (sa manette, son clavier, sa souris, traduits par son preset) et l'envoie
par un tube nommé, 250 fois par seconde. Le tube et la trame de 64 octets sont les mêmes que dans les forks
Lossnear de Ryujinx, melonDS et ReLink. Le fork nourrit le moteur `virtual_gamepad`, que chaque manette émulée
écoute toujours. Les boutons sont positionnels : A à droite, B en bas, X en haut, Y à gauche. Le mappage propre
du joueur 1 est vidé pour la session, sinon un geste appuierait deux boutons. Retour + Start est retiré, parce
que c'est la combinaison qui ouvre le menu de Lossnear. Si le tube casse, plus rien ne reste appuyé.

### `LOSSNEAR_TEXT_INPUT_PIPE=<tube>` : le clavier à l'écran de Lossnear

Fichiers : `src/yuzu/lossnear_text.cpp`, `src/yuzu/lossnear_text.h`, `src/yuzu/applets/qt_software_keyboard.cpp`.

Quand un jeu demande du texte, la demande part à Lossnear par son tube au lieu d'ouvrir la boîte Qt d'Eglantine,
qu'on ne peut pas atteindre à la manette. Le protocole est le même que celui du fork Lossnear de Ryujinx : une
ligne JSON dans chaque sens. Cela vaut pour le clavier normal et pour le clavier intégré. Si le tube ne répond
pas, la boîte d'Eglantine revient.

## La publication

Ce fork ne publie rien lui-même. L'émulateur que Lossnear installe (case Switch 2 de l'écran des émulateurs) est
compilé et publié par le dépôt de l'application, avec l'archive du source de ce fork à côté.
