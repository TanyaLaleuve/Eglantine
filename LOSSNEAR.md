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

## La publication

Ce fork ne publie rien lui-même. L'émulateur que Lossnear installe (case Switch 2 de l'écran des émulateurs) est
compilé et publié par le dépôt de l'application, avec l'archive du source de ce fork à côté.
