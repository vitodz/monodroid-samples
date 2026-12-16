# AtlasScape — Discussion et décisions

_Journal du projet — démarré le 16/12/2026_

## 1. Objectif

Créer une application de **planification radio télécom** (type Atoll / Planet)
en **full 3D sous Unreal Engine 5.9**, utilisable **dans le navigateur**
et capable de fonctionner **hors ligne**.

- **Nom retenu : AtlasScape**
- Emplacement prévu sur le PC : `D:\AtlasScape`

## 2. Unreal Engine 5.9 et le navigateur (vérifié le 16/12/2026)

- UE 5.9 est sorti le 10/12/2026.
- La nouveauté « navigateur » est une **plateforme cible Web** : on exporte le
  projet pour qu'il tourne dans Chrome (WebAssembly + WebGPU).
  Ce n'est **pas** l'éditeur qui tourne dans le navigateur.
- Statut : **expérimental**.
  - Rendu mobile : mobile deferred sur PC, mobile forward sur téléphone.
  - Non supportés : Nanite, virtual shadow maps, ray tracing matériel.
  - Pas de multijoueur en version web.
  - Chrome est le navigateur recommandé.
- Points où les sources se contredisent :
  - Build source (GitHub) obligatoire, ou version Launcher suffisante ?
  - Projet C++ obligatoire, ou Blueprint seul accepté ?
  - Emscripten SDK 6.0.10 demandé (une seule source).
  - **Hypothèse de travail : build source + projet C++ + Chrome.**

**Décision :** on travaille avec Unreal 5.9 **Web**. Epic améliorera
l'export web avec le temps, donc l'architecture doit permettre de suivre ces
évolutions sans tout refaire.

## 3. Architecture retenue (100 % hors ligne)

```
PC (sans internet)
├── Serveur local AtlasScape (C++)
│   ├── lit les cartes : MNT, clutter, bâtiments
│   ├── calcule la propagation et la couverture (RSRP, SINR, best server…)
│   └── sert les données à Chrome (localhost)
└── Chrome → client Unreal 5.9 Web (WebAssembly / WebGPU)
    └── terrain 3D, sites, antennes, cartes de couverture
```

Principes :
- **Le calcul radio est indépendant d'Unreal.** C'est une bibliothèque C++
  portable (le dossier `Core/`), réutilisable par le serveur local, un plugin
  Unreal, ou du WebAssembly.
- **Les cartes restent sur le disque**, pas dans le build Unreal.
- **Risque n°1 à tester d'abord :** le client Unreal Web peut-il faire des
  requêtes HTTP vers `localhost` ? Sinon, solutions de secours :
  - intégrer les données d'une zone dans le build ;
  - passer par une couche JavaScript.

## 4. Cartes et mode hors ligne

- **Aucune API de cartes en ligne n'est nécessaire.** Avec les cartes en local,
  tout fonctionne hors ligne, comme Atoll et Planet.
- Couches nécessaires :

  | Couche | Rôle | Formats |
  |---|---|---|
  | MNT / DTM | altitude, indispensable | `.bil` + `.hdr`, GeoTIFF, format Planet |
  | Clutter | pertes selon le milieu | mêmes formats + table des classes |
  | Bâtiments / vecteurs | zones denses, 3D | Shapefile, MapInfo, `.bil` de hauteurs |

- Un KML seul (frontières, sites) ne suffit pas : il ne contient pas le relief.
- Le **GPS fonctionne sans internet**. Ses coordonnées sont en WGS84, comme le KML.
- L'entreprise possède déjà des cartes (Atoll / Planet).
  - Ces données sont **souvent sous licence et confidentielles** : vérifier les
    droits avant usage.
  - Ne pas les mettre en ligne ni dans un dépôt.
- **Méthode :**
  - développer avec des **données publiques gratuites** :
    - Copernicus DEM 30 m pour l'altitude ;
    - ESA WorldCover 10 m pour le clutter ;
    - OpenStreetMap pour les bâtiments ;
  - AtlasScape lit les **formats standards** (BIL/HDR, GeoTIFF…) ;
  - au bureau, hors ligne, on pointe l'application vers les cartes de l'entreprise.
- Projection de calcul : UTM. L'Algérie couvre les zones 29 à 32 Nord.

## 5. Répartition du travail

- **Claude (session cloud)** :
  - le moteur de propagation C++ ;
  - le serveur local ;
  - le plugin Unreal (code C++) ;
  - les scripts de préparation des données.
  Claude ne peut pas faire tourner Unreal (pas de GPU ni de Windows).
- **Utilisateur (PC Windows)** :
  - installer UE 5.9, Visual Studio et le SDK Emscripten ;
  - compiler et tester dans Chrome ;
  - renvoyer les erreurs à Claude.

## 6. Étapes

0. **Test minimal Unreal Web**
   - projet C++ vide exporté en web et ouvert dans Chrome ;
   - chargement d'un fichier depuis `localhost` ;
   - affichage d'un terrain autour d'Alger.
1. Données : import du MNT, du clutter, des bâtiments, des sites (CSV/KML)
   et des diagrammes d'antennes (`.msi`).
2. Moteur de propagation :
   - espace libre, COST-231 Hata ;
   - diffraction Deygout sur profil de terrain ;
   - plus tard, ray tracing simplifié.
3. Couvertures : RSRP par secteur, best server, SINR (grilles raster).
4. Visualisation 3D :
   - terrain, sites, azimut et tilt des antennes ;
   - couverture drapée sur le terrain ;
   - profil en coupe entre deux points.
5. Fonctions avancées : voisins, PCI, trafic, import de drive tests GPS.

## 7. Pendant le téléchargement d'UE 5.9

Côté PC (voir `01-installation-pc.md`) :
- Visual Studio 2022 avec la charge de travail C++ « Développement de jeux » ;
- SDK Emscripten ;
- Chrome à jour.

Côté Claude : démarrage du moteur de calcul `Core/`, utilisable sans Unreal.
Test de téléchargement Copernicus réussi : tuile N36 E003 (Alger),
altitudes de 0 à 2026 m.

### Réalisé le 16/12/2026
- Moteur `Core/` en C++17 sans dépendance, 49 tests OK :
  - UTM ;
  - BIL/HDR ;
  - antennes MSI ;
  - modèles FSPL, Hata et SPM ;
  - diffraction Deygout ;
  - clutter ;
  - RSRP, best server et SINR.
- Démo Alger : 18 secteurs **fictifs** sur le relief réel (Copernicus 30 m),
  calculés à 25 m de résolution en 8 s environ.
  Aperçu : `docs/images/alger_demo_rsrp.png`.
- Choix techniques :
  - **Diffraction :** seuls les obstacles qui coupent la ligne de vue comptent.
    Le dégagement du sol est déjà inclus dans Hata et SPM.
  - **Hauteur effective :** l'antenne est mesurée au-dessus de la hauteur moyenne
    du profil, avec un plancher de 20 m (ou la hauteur du mât si elle est plus basse).
  - **Données locales :** le dossier `Data/` reste en local et n'est jamais envoyé
    sur Git.
