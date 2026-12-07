[![License](https://img.shields.io/github/license/jipem01/evnlight?color=blue)](LICENSE)
# evnlight

**evnlight** est un client de configuration pour moniteurs Philips Evnia sous Windows. Cette alternative légère à Evnia Precision Center permet de sélectionner les sources, de partager l'écran (PIP et PBP), d’inverser les sources et de régler Ambiglow depuis une seule fenêtre. Un preset peut aussi être appelé depuis la zone de notification, un raccourci clavier ou une commande.

L’application est écrite en C++17 et utilise Win32 et WinUSB. Elle se veut légère et minimaliste afin de permettre son maintien dans la zone de notfication sans impacter les performances de l'hôte. Sur la configuration de test, l'empreinte mémoire est inférieur à 4Mo. Pour limiter le travail CPU au repos, evnlight utilise la boucle de messages Windows et suspend sa lecture périodique dès que la fenêtre est masquée. Les contrôles et les polices sont alors libérés.

## Installation

Télécharger `evnlight.exe` depuis [les releases](https://github.com/jipem01/evnlight/releases), le placer dans un dossier permanent et le lancer. Relier le port USB amont du moniteur au PC, en plus du câble vidéo. Si l’ouverture USB échoue, fermer Precision Center ou un autre outil qui utilise le même pont USB, puis cliquer sur **Détecter**.

## Piloter l’écran

Choisir l’écran USB à gauche. À droite, régler le mode vidéo, les sources et Ambiglow. Les libellés en gras indiquent les changements en attente. **Appliquer à l’écran** devient disponible lorsqu’un réglage diffère du dernier état lu. Une lecture est programmée toutes les 15 secondes pendant que la fenêtre est visible. Les réglages en cours d’édition sont conservés et comparés à la nouvelle lecture. **Lire l’état** recharge immédiatement les réglages du moniteur.

Le sélecteur **Affichage Windows** sert à consulter la résolution et la fréquence configurées pour un affichage. En présence de plusieurs écrans, vérifier séparément l’écran USB piloté et l’affichage Windows consulté (affichage multiples supporté mais non testé). L'état de SmartImage et Adaptive-Sync sont lus sur le moniteur lorsqu’ils sont disponibles.

![Fenêtre principale de evnlight](docs/fenetre.png)

## Créer et rappeler un preset

1. Choisir les sources et les réglages Ambiglow dans la fenêtre principale.
2. Saisir un nom dans **Preset**, par exemple `travail-dp`. Utiliser des minuscules non accentuées, des chiffres, des tirets ou des caractères de soulignement.
3. Dans **Presets**, choisir **Enregistrer les réglages sous le nom saisi**. Un remplacement demande confirmation.
4. Pour rappeler la configuration, sélectionner son nom puis cliquer sur **Appliquer**. Pour la modifier, utiliser **Charger le preset dans les réglages**.

![Menu de gestion des presets de evnlight](docs/presets.png)

Ces captures proviennent de la version native utilisée sur le PC de test. L’identifiant USB et le nom du preset personnel sont masqués.

Le clic droit sur l’icône de notification donne accès aux presets. Les raccourcis **Ctrl + Alt + 1 à 4** correspondent respectivement à `pc`, `partage`, `partage-inverse` et `pip` lorsque ces presets existent et que Windows accorde le raccourci. Le menu **Options** propose le démarrage minimisé et le lancement à l’ouverture de session. Les presets personnalisés sont enregistrés dans `%LOCALAPPDATA%\PhilipsEvnia\evnia-presets.json`. Les valeurs par défaut sont intégrées à l’exécutable.

## Ligne de commande

Depuis le dossier de l’exécutable, ajouter `notray` pour exécuter une commande et quitter sans ouvrir de fenêtre ni créer d’icône.

| Commande | Effet |
| --- | --- |
| `.\evnlight.exe notray list-devices` | Lister les identifiants des écrans USB détectés. |
| `.\evnlight.exe notray list-presets` | Lister les presets du profil courant. |
| `.\evnlight.exe notray status` | Lire le modèle, le mode et les sources. |
| `.\evnlight.exe notray apply partage --dry-run` | Afficher la configuration demandée, sans écrire sur l’écran. |
| `.\evnlight.exe notray apply partage` | Appliquer le preset DP principal et HDMI 2 secondaire fourni par défaut. |
| `.\evnlight.exe notray swap` | Inverser les sources en PBP ou en PIP. |
| `.\evnlight.exe notray --device ID status` | Cibler un écran précis en remplaçant `ID` par un identifiant de `list-devices`. |
| `.\evnlight.exe --minimized` | Lancer l’application dans la zone de notification. |

Les commandes retournent 0 en cas de succès et 1 en cas d’erreur. Le preset `pc` fourni par défaut rétablit le DisplayPort en plein écran. Les presets peuvent inclure mode, couleur, intensité et vitesse Ambiglow selon l’effet choisi.

## Compatibilité et responsabilité

Le pilotage a été testé sur le **Philips Evnia 34M2C5501A**. D’autres modèles pourraient utiliser le même protocole, mais leur compatibilité reste à tester. Cette version vérifie la référence du moniteur et limite les commandes au modèle reconnu. En cas de retour sur un autre écran, indiquer sa référence exacte et la version de son firmware si elle est disponible.

Projet indépendant, sans affiliation ni validation de Philips. Le logiciel est fourni sans garantie et son utilisation se fait **aux risques et périls de l’utilisateur**. Garder les boutons physiques de l’écran accessibles lors des premiers essais pour pouvoir resélectionner une entrée vidéo.

## Compiler

Sous Windows avec MinGW-w64 et ses outils `g++` et `windres`, lancer `native\build.cmd`. Le résultat est `evnlight.exe` à la racine du projet. En mode non interactif, utiliser `native\build.cmd --no-pause`. Le journal de compilation se trouve dans `native\compilation.log`.

La release Windows x64 est compilée à partir des sources, puis testée avec les commandes de liste, de simulation et de gestion d’erreur. Les tests de release n’accèdent à aucun moniteur physique.
