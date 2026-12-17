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

## 8. Étape 1 : la carte dans le navigateur (décidée le 16/12/2026)

**Objectif :**
- afficher la carte comme une carte classique, avec le relief ;
- lire sous la souris les coordonnées GPS, l'altitude et la classe de clutter ;
- poser les sites de l'opérateur, qui seront des **assets Unreal** ;
- afficher les bâtiments en **boîtes grises**.

### Cesium : ce qui a été vérifié
- **Cesium for Unreal ne supporte pas officiellement la cible Web de la 5.9.**
  La demande est ouverte sur GitHub (issue #1923). Une seule expérience
  communautaire, non officielle, l'a fait marcher en recompilant cesium-native
  en wasm64.
- **Les données Cesium ion** (Cesium OSM Buildings, World Terrain) sont diffusées
  en ligne.
  - Les **extraire pour un usage hors ligne n'est pas autorisé** avec une licence
    standard.
  - Il faut une licence hors ligne, ou Cesium ion Self-Hosted (sur devis).
  - À vérifier avec la licence Cesium de l'utilisateur.

### Décision
- **Phase en ligne :** Cesium peut servir dans l'**éditeur Unreal** (PC, en ligne)
  pour visualiser et préparer.
- **Version hors ligne et Web :** on **reconstruit le sol et les bâtiments à partir
  des sources libres d'origine.** C'est la même donnée que Cesium OSM Buildings,
  mais légalement réutilisable hors ligne :
  - relief : Copernicus DEM 30 m ;
  - clutter : ESA WorldCover 10 m ;
  - bâtiments : OpenStreetMap, complété par les empreintes ouvertes Google et Microsoft,
    via **Overture Maps** sur AWS S3 (licence ODbL, attribution obligatoire).
    Geofabrik restait injoignable depuis la session cloud.
- **Format :** un « tile pack » de tuiles **glTF (.glb)**, importables dans Unreal,
  avec un repère local en UTM décrit dans `georef.json`.

### Pipeline (dans `scripts/`)
1. `fetch_copernicus_dem.py` : relief → `Data/dem/*.bil`
2. `fetch_worldcover.py` : clutter → `Data/clutter/*.bil`
   - table des classes : `samples/clutter/worldcover_classes.csv`
3. `fetch_overture_buildings.py` : bâtiments → `Data/osm/*.geojson`
   - variante : `extract_osm_buildings.py` depuis un fichier `.pbf` OSM
4. `build_tile_pack.py` : tuiles terrain + fond de carte + boîtes grises
   → `Data/tilepack/<zone>/`

Premier tile pack d'Alger (8 × 8 km) :
- 16 tuiles de 2 km, pas de 30 m, texture de 512 px ;
- **57 223 bâtiments** en boîtes grises ;
- environ 50 Mo, généré en 1 minute.

Hauteur des bâtiments : la hauteur réelle quand elle est connue, sinon le nombre
d'étages × 3 m + 1, sinon 9 m par défaut. Environ 5 % seulement des bâtiments
ont une hauteur ou un nombre d'étages connu.

Aperçus : `docs/images/alger_tilepack_*.jpg`.

### Visionneuse web de contrôle (17/12/2026)
- `viewer/index.html` est une page three.js qui lit un tile pack :
  - relief, fond de carte et bâtiments ;
  - sous la souris : latitude, longitude, altitude, clutter et coordonnées UTM ;
  - sites lus depuis un CSV, avec pylône et antennes orientées (azimut et tilt),
    cliquables pour voir leurs secteurs.
- Elle sert à **vérifier les données sans Unreal**. Unreal reste la cible.
- Utilisation en local : copier le tile pack dans `viewer/pack/` et `sites.csv`
  dans `viewer/`, puis lancer `python -m http.server` dans `viewer/`.
- Une version en ligne privée a été créée sur claude.ai (« AtlasScape — Alger 3D »).

## 9. Projet Unreal (17/12/2026)

Unreal 5.9 est installé sur le PC. Le projet `Unreal/AtlasScape` est créé, avec le
plugin `AtlasScape`. Guide : `docs/02-unreal.md`.

**Composants du plugin :**
- `AtlasTilePack` :
  - lit le tile pack (`georef.json`, `.glb`, `clutter.png`, `sites.csv`) en simples
    fichiers, ou par HTTP en secours ;
  - construit les maillages (ProceduralMeshComponent) ;
  - fournit les conversions GPS ↔ monde, l'altitude du sol, le clutter et le
    lancer de rayon sur le terrain.
- `AtlasSite` : asset « site » (pylône et une antenne par secteur, orientée selon
  l'azimut et le tilt). On peut en faire une Blueprint enfant avec ses propres modèles.
- `AtlasMapPawn` et `AtlasPlayerController` : caméra de type carte et sélection des sites.
- `AtlasHUD` : affichage à l'écran (chargement, coordonnées, site sélectionné,
  noms des sites). Il est dessiné directement, sans asset à créer.
- `AtlasGameMode` : un niveau vide suffit ; la carte, les lumières et le ciel sont
  ajoutés automatiquement.

**Choix techniques :**
- Lecteur glTF minimal maison, sans plugin tiers, pour rester compatible avec le Web.
- Altitude et visée de la souris calculées sur la grille du terrain, sans collision
  physique : c'est plus léger pour le navigateur.
- Repère X = Est, Y = Sud, Z = Haut en cm, comme Cesium for Unreal.
- Conversion GPS ↔ UTM vérifiée identique au moteur `Core` (écart de 0 m).
- **Non compilé côté Claude** (pas d'Unreal dans la session cloud) : à compiler et
  tester sur le PC.
