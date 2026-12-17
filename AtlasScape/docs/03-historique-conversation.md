# AtlasScape — Historique de la conversation (session cloud, 16 et 17/12/2026)

Résumé chronologique de la conversation qui a lancé le projet, pour la reprendre
dans une autre session, par exemple la session locale sur le PC dans `D:\Unreal`.
Les décisions détaillées sont dans `00-discussion-et-decisions.md`.

## 1. Unreal 5.9 et le navigateur
- **Demande :** utiliser Unreal 5.9 avec sa nouveauté « navigateur ».
- **Vérification :** UE 5.9 est sorti le 10/12/2026. La nouveauté est la **cible
  d'export Web** (WebAssembly + WebGPU), **expérimentale**. Ce n'est pas l'éditeur
  dans le navigateur.
  - Rendu mobile.
  - Pas de Nanite, de virtual shadow maps ni de ray tracing.
  - Pas de multijoueur.
  - Chrome recommandé.
  - Les sources se contredisent sur deux points : build source ou version Launcher,
    projet C++ ou Blueprint seul.

## 2. Le projet
- **But :** un outil de planification radio type Atoll / Planet, en **full 3D sous
  Unreal**, utilisable **dans le navigateur**.
- **Options proposées :**
  - A — export Web 5.9 ;
  - B — Pixel Streaming ;
  - C — CesiumJS / three.js.
- **Choix de l'utilisateur : A, Unreal 5.9 Web.** Epic améliorera l'export plus tard.
- **Architecture :** le moteur de calcul radio en C++ est indépendant d'Unreal.
  Unreal sert à l'affichage. Tout fonctionne **hors ligne**.

## 3. Cartes et mode hors ligne
- Aucune API de cartes n'est nécessaire : tout fonctionne hors ligne avec des
  cartes locales. Le GPS fonctionne sans internet.
- L'entreprise a déjà des cartes (MNT, clutter, bâtiments).
  - Elles sont **sous licence et confidentielles** : ne jamais les mettre en ligne.
  - On développe donc avec des données publiques, et AtlasScape lit les mêmes formats.

## 4. Nom
- Propositions : Tassili RF, Hoggar, AtlasWave, SignalScape…, puis des variantes avec OTA et DZ.
- **Choix final : AtlasScape.**

## 5. Moteur de calcul `Core/` (C++17, 49 tests OK)
- **Géodésie :** conversion WGS84 ↔ UTM.
- **Formats :** cartes BIL/HDR, antennes MSI.
- **Modèles :** espace libre, Hata / COST-231, SPM (K1 à K6), diffraction Deygout, clutter.
- **Résultats :** RSRP, best server, SINR.
- **Démo Alger :** 18 secteurs **fictifs** sur le relief Copernicus, calculés en 8 s.
- **Corrections apportées :**
  - la diffraction ne compte que les obstacles qui coupent la ligne de vue ;
  - la hauteur effective de l'antenne est mesurée au-dessus de la hauteur moyenne
    du profil, avec un plancher de 20 m.
- **Modèle non calibré :** les niveaux sont pessimistes.

## 6. Étape 1 : la carte, les bâtiments et les sites
- **Demande :** poser la carte comme une carte classique, avec les coordonnées GPS,
  le relief et le clutter, puis les sites de l'opérateur en assets Unreal, et des
  bâtiments en boîtes grises via la licence Cesium.
- **Vérifié :**
  - Cesium for Unreal n'est **pas** supporté officiellement en Web 5.9.
  - **Extraire** les données Cesium ion pour un usage hors ligne **n'est pas autorisé**
    sans licence spéciale (offline ou Self-Hosted).
- **Décision :** Cesium seulement en ligne, dans l'éditeur. Pour le hors ligne, on
  reconstruit à partir des sources libres d'origine :
  - relief : Copernicus 30 m ;
  - clutter : ESA WorldCover 10 m ;
  - bâtiments : OpenStreetMap, Google et Microsoft, via **Overture Maps**.
    Geofabrik est resté injoignable depuis la session cloud.
- **Résultat :** un « tile pack » d'Alger de 8 × 8 km :
  - 16 tuiles glTF avec le fond de carte ;
  - **57 223 bâtiments** ;
  - `georef.json` et `clutter.png`.
- **Visionneuse de contrôle :** une page web three.js (`viewer/`), aussi créée comme
  page privée sur claude.ai : « AtlasScape — Alger 3D ».
- Point ouvert : la licence Cesium exacte de l'utilisateur n'est pas encore connue.

## 7. Projet Unreal (étape 1)
- Unreal 5.9 est installé sur le PC.
- Projet `Unreal/AtlasScape`, avec le plugin `AtlasScapeRuntime` :
  - `AtlasTilePack` : la carte, avec les conversions GPS ↔ monde, l'altitude et le clutter ;
  - `AtlasSite` : le pylône et les antennes orientées ;
  - `AtlasMapPawn` et `AtlasPlayerController` : la caméra carte et la sélection des sites ;
  - `AtlasHUD` : l'affichage à l'écran ;
  - `AtlasGameMode` : rend un niveau vide suffisant.
- Le tile pack d'Alger est inclus dans `Content/TilePack/alger`.
- Guide : `02-unreal.md`.
- **Non compilé** dans la session cloud. La conversion GPS ↔ UTM du plugin a été
  vérifiée identique à celle de `Core` (écart de 0 m).

## 8. Travail sur le PC
- L'utilisateur veut que le projet tourne **sur son PC**, dans `D:\Unreal`, et pas
  depuis Git.
- La liaison Remote Control fonctionne avec le PC `DESKTOP-PT8HQ5I`, mais l'accès à
  un PC **Windows** depuis une session cloud n'est pas disponible pour ce compte.
- **Solution :** une **session Claude Code locale** dans `D:\Unreal`, ouverte depuis
  l'application Desktop (onglet Code → Local → dossier `D:\Unreal`). GitHub ne sert
  que de transport, une seule fois.
- **Messages donnés à la session locale :**
  1. Récupérer la branche `claude/zealous-goodall-lmcpq9`, copier le projet dans
     `D:\Unreal\AtlasScape`, compiler `AtlasScapeEditor` en Win64 Development et
     corriger les erreurs.
  2. Sans clic dans l'éditeur : créer le niveau `/Game/Maps/Main` et les matériaux
     `M_AtlasTerrain` (Unlit, `BaseMap` → Emissive) et `M_AtlasBuilding` (`Color` → Base Color)
     par script Python. Régler les cartes par défaut, puis lancer le jeu avec
     `UnrealEditor.exe AtlasScape.uproject -game -windowed -ResX=1600 -ResY=900 -log`.

## 9. Suite prévue
1. Compilation et test sur le PC. Attendu : la carte d'Alger, les bâtiments,
   2 sites dans la zone, et les coordonnées sous la souris.
   - Si les faces sont invisibles : cocher `bFlipWinding` sur l'acteur AtlasTilePack.
2. Export Web 5.9 (Platforms → Web), puis test dans Chrome. Le serveur doit peut-être
   envoyer les en-têtes COOP/COEP.
3. Couverture radio dans Unreal : appeler `Core`, puis draper RSRP, best server et
   SINR sur le terrain.
4. Calibration du modèle avec des drive tests, et import des vraies cartes de
   l'entreprise, en local seulement.
