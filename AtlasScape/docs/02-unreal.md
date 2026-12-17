# AtlasScape dans Unreal 5.9 — étape 1

Le projet `Unreal/AtlasScape` affiche la carte d'Alger hors ligne :
- **Terrain :** relief et fond de carte.
- **Bâtiments :** 57 223 boîtes grises.
- **Sites radio :** des assets Unreal (pylône et antennes orientées).
- **Sous la souris :** latitude, longitude, altitude, clutter et coordonnées UTM.

Tout le code est dans le plugin `Plugins/AtlasScape`. Les données de la carte sont
déjà incluses dans `Content/TilePack/alger` : aucun script à lancer.

> Ce code n'a pas pu être compilé côté Claude, faute d'Unreal dans la session cloud.
> Il utilise des API stables d'UE5. S'il y a une erreur de compilation, copiez le
> message de l'Output Log ou de Visual Studio et envoyez-le à Claude.

## 1. Récupérer le projet

Récupérer le projet :
```bash
git clone -b claude/zealous-goodall-lmcpq9 https://github.com/vitodz/monodroid-samples.git D:\AtlasScape-src
```

Puis copier le dossier `D:\AtlasScape-src\AtlasScape\Unreal\AtlasScape` vers `D:\AtlasScape\Unreal\AtlasScape`.

## 2. Compiler et ouvrir

1. Faire un clic droit sur `AtlasScape.uproject`, puis
   **Generate Visual Studio project files**.
   - Si Windows demande la version, choisir **5.9**.
2. Double-cliquer sur `AtlasScape.uproject`.
   - Unreal propose de compiler les modules manquants : répondre **Oui**.
   - Si ça échoue, ouvrir `AtlasScape.sln` dans Visual Studio, choisir
     **Development Editor / Win64**, puis faire **Générer**. Le message d'erreur exact
     est dans la fenêtre « Sortie ».

## 3. Créer le niveau (une seule fois)

1. **File → New Level → Empty Level**.
2. L'enregistrer sous `Content/Maps/Main`.
3. Ouvrir **Edit → Project Settings → Maps & Modes** :
   - **Editor Startup Map** = `Main` ;
   - **Game Default Map** = `Main` ;
   - **Default GameMode** doit déjà valoir `AtlasGameMode`. Sinon, le choisir.

Le niveau peut rester vide : au lancement, `AtlasGameMode` ajoute lui-même la carte
(`AtlasTilePack`), la lumière et le ciel.

## 4. Tester dans l'éditeur

Cliquer sur **Play**. On doit voir :
- **En haut à gauche :** « Chargement x / 31 », puis « Carte chargée : 16 tuiles, 2 sites (4 hors zone) ».
- **La carte d'Alger :** relief, mer et bâtiments gris.
- **En bas à gauche :** latitude, longitude, altitude, clutter et UTM sous la souris.
- **Les sites :** ALG_CENTRE et ALG_BOUZAREAH, avec leur nom au-dessus.
  Un clic sur un site affiche ses secteurs en bas à droite.

**Commandes :**

| Action | Effet |
|---|---|
| Clic gauche + glisser | Déplacer |
| Clic droit + glisser | Pivoter |
| Molette | Zoom |
| W / A / S / D ou flèches | Déplacer |
| Q / E | Tourner |
| Touche Origine (Home) | Vue d'ensemble |

## 5. Couleurs du fond de carte (recommandé, 5 minutes)

Sans matériau dédié, le terrain est d'une couleur unie : le relief se voit grâce à
la lumière. Pour afficher le fond de carte (forêts, bâti, mer…), créer deux matériaux
dans `Content/AtlasScape`. Les noms doivent être exacts.

1. **`M_AtlasTerrain`**
   - Dans le panneau Details, mettre **Shading Model = Unlit**.
   - Ajouter un nœud **TextureSampleParameter2D** nommé exactement **`BaseMap`**.
     Lui donner n'importe quelle texture par défaut.
   - Relier sa sortie RGB à **Emissive Color**.
2. **`M_AtlasBuilding`**
   - Ajouter un nœud **VectorParameter** nommé exactement **`Color`**.
   - Le relier à **Base Color**.
   - Mettre **Roughness = 0.9**.

Le plugin les trouve tout seul. Ils seront aussi inclus dans le build Web : le
dossier `/Game/AtlasScape` est déjà déclaré dans `DefaultGame.ini`.

## 6. Exporter pour le navigateur (Web 5.9)

1. Menu **Platforms → Web → Package Project** (le nom peut être « Wasm »).
   Choisir un dossier de sortie.
2. Servir ce dossier en local, par exemple :
   ```bash
   python -m http.server 8000
   ```
3. Ouvrir `http://localhost:8000` dans **Chrome**.
   - Si Chrome se plaint de `SharedArrayBuffer` ou de « cross-origin isolation »,
     il faut un serveur qui envoie les en-têtes COOP/COEP. Utiliser alors le script
     ou le serveur fourni par Epic avec le build Web.

Les fichiers de la carte sont inclus dans le build (`DirectoriesToAlwaysStageAsUFS`).
Tout fonctionne donc **hors ligne**.

## Réglages utiles (acteur AtlasTilePack)

Pour régler la carte, la poser soi-même dans le niveau : **Place Actors**, chercher
« AtlasTilePack ». Ses options :

| Option | Rôle |
|---|---|
| `PackDirectory` | Dossier du tile pack sous `Content` (par défaut `TilePack/alger`) |
| `SitesFile` | Fichier CSV des sites, dans ce dossier |
| `bLoadBuildings`, `bLoadSites` | Activer ou masquer les couches |
| `SiteClass` | Une **Blueprint enfant d'AtlasSite** pour donner vos propres modèles 3D aux sites |
| `SiteVisualScale` | Grossissement des pylônes (×6 par défaut, sinon ils sont invisibles de loin) |
| `bFlipWinding` | À cocher si le terrain ou les bâtiments apparaissent « à l'envers » (faces invisibles) |
| `BaseUrl` | Secours : charger les tuiles par HTTP si elles ne sont pas sur le disque |

Fonctions Blueprint disponibles :
- `GeoToWorld` / `WorldToGeo` : GPS ↔ position Unreal ;
- `GroundAltitudeAt` : altitude du sol ;
- `ClutterAt` / `ClutterName` : classe de clutter et son nom ;
- `RaycastTerrain` : point du terrain visé par un rayon ;
- `GetSites` : liste des sites.

**Repère :** X = Est, Y = Sud, Z = Haut, en centimètres. Z = 0 correspond au niveau
de la mer, et l'origine est le centre du tile pack. C'est la même convention que
Cesium for Unreal.

## Quoi m'envoyer après le test

1. Est-ce que ça compile ? Sinon, le premier message d'erreur.
2. Une capture d'écran en mode Play.
3. Le résultat du build Web : est-ce que la carte s'affiche dans Chrome ? Sinon, les
   erreurs de la console de Chrome (F12).
