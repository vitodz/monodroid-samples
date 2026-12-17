# AtlasScape

Plateforme de **planification radio en 3D** (type Atoll / Planet), basée sur
**Unreal Engine 5.9 (cible Web)**, fonctionnant **hors ligne**.

- Décisions et historique : [docs/00-discussion-et-decisions.md](docs/00-discussion-et-decisions.md)
- Préparation du PC : [docs/01-installation-pc.md](docs/01-installation-pc.md)
- **Projet Unreal 5.9 (étape 1)** : [docs/02-unreal.md](docs/02-unreal.md)

## Contenu

| Dossier | Rôle |
|---|---|
| `Unreal/AtlasScape/` | Projet Unreal 5.9 + plugin AtlasScape (carte, sites, caméra, HUD) avec le tile pack d'Alger |
| `viewer/` | Visionneuse web three.js pour contrôler un tile pack sans Unreal |
| `Core/` | Moteur de calcul radio en C++17, sans dépendance, indépendant d'Unreal |
| `scripts/` | Préparation des données (MNT Copernicus) et aperçus 2D |
| `samples/` | Données de démonstration (sites **fictifs** autour d'Alger) |
| `docs/` | Documentation et décisions |
| `Data/` | Cartes et résultats **locaux**, jamais envoyés sur Git (voir `.gitignore`) |

## Moteur de calcul (`Core/`) — état actuel

- **Géodésie :** conversion WGS84 ↔ UTM (zones 29 à 32 pour l'Algérie).
- **Cartes :** lecture et écriture ESRI **BIL/HDR** (8, 16 et 32 bits, flottant),
  en coordonnées géographiques ou UTM.
- **Antennes :**
  - format Planet / **MSI** ;
  - antenne par défaut 3GPP (65°, 17 dBi) ;
  - tilt mécanique et électrique.
- **Propagation :**
  - espace libre ;
  - Okumura-Hata / COST-231 ;
  - **SPM** (même forme que le modèle standard d'Atoll, K1 à K6 réglables pour la calibration) ;
  - diffraction **Deygout** sur le profil du terrain (courbure de la Terre k = 4/3) ;
  - pertes de **clutter** par classe.
- **Couvertures :**
  - RSRP du meilleur serveur ;
  - **best server** ;
  - **SINR** (interférences co-canal, facteur de charge) ;
  - affaiblissement de parcours ;
  - statistiques par secteur.
- **Sorties :**
  - rasters BIL (relisibles par Atoll, QGIS…) ;
  - images PNG avec légende ;
  - `bounds.json` avec les coins en WGS84, pour draper sur le terrain 3D.

### Compiler (Windows, Linux ou Mac)
```bash
cmake -S Core -B Core/build -DCMAKE_BUILD_TYPE=Release
```
```bash
cmake --build Core/build --config Release
```
Lancer les tests (49 vérifications) :
```bash
Core/build/atlasscape_tests
```

### Démo Alger (données publiques)
Télécharger le MNT Copernicus 30 m, gratuit (environ 70 Mo une seule fois, ensuite hors ligne) :
```bash
python scripts/fetch_copernicus_dem.py --bbox 36.60 2.85 36.85 3.25 --out Data/dem/alger_dem
```
Calculer la couverture (environ 8 s sur 18 secteurs) :
```bash
Core/build/atlasscape coverage --dem Data/dem/alger_dem.bil --sites samples/alger_demo/sites.csv --res 25 --radius 8000 --out Data/results/alger_demo
```
Générer un aperçu 2D :
```bash
python scripts/preview_coverage.py --results Data/results/alger_demo --dem Data/dem/alger_dem --sites samples/alger_demo/sites.csv --layer rsrp --out preview.png
```
Bilan de liaison en un point :
```bash
Core/build/atlasscape point --dem Data/dem/alger_dem.bil --sites samples/alger_demo/sites.csv --lat 36.75 --lon 3.06
```

Couverture RSRP de démonstration (sites fictifs, modèle SPM **non calibré**) :

![RSRP Alger](docs/images/alger_demo_rsrp.png)

### Format des sites (`sites.csv`)
```
site,sector,lat,lon,height_m,azimuth_deg,mech_tilt_deg,elec_tilt_deg,pilot_power_dbm,freq_mhz,antenna,losses_db
```
- `antenna` : nom d'un fichier `.msi` du dossier `--antennas`, ou `default`.
- Séparateur `,` ou `;`.

### Limites connues (à traiter)
- **Modèle non calibré.** Hata urbain est pessimiste : calibrer K1 à K6 avec des
  mesures (drive tests).
- **MNT de surface.** Copernicus est un MNS : il inclut bâtiments et arbres.
  En ville, la diffraction peut alors être comptée deux fois. Réduire `--k4` si
  besoin, ou utiliser un vrai MNT d'entreprise.
- **Formats à ajouter :**
  - GeoTIFF directement dans le moteur ;
  - format Planet (fichier `index`) ;
  - vecteurs (bâtiments, KML).

## Prochaines étapes
1. Test minimal Unreal 5.9 Web (étape 0) : dès que l'installation est terminée.
2. Serveur local (HTTP sur `localhost`) qui expose le moteur au client Unreal.
3. Client Unreal : terrain 3D, sites, antennes, couverture drapée.
