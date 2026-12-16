# AtlasScape — Préparation du PC (Windows)

À faire pendant le téléchargement d'Unreal Engine 5.9.
Les versions exactes sont à confirmer dans la doc officielle d'Epic,
page « Web Platform » / « Packaging for Web » de la 5.9.

## 1. Dossier du projet
```
D:\AtlasScape\
├── Core\        moteur de calcul radio (C++, fourni par Claude)
├── Server\      serveur local (plus tard)
├── Unreal\      projet Unreal AtlasScape (C++)
├── Data\        cartes : MNT, clutter, bâtiments — NE PAS mettre en ligne
└── docs\        documentation et décisions
```

## 2. Visual Studio
- Installer la version de Visual Studio recommandée par Epic pour UE 5.9.
- Cocher la charge de travail **« Développement de jeux en C++ »**.
- Ajouter dans « Composants individuels » :
  - le SDK Windows ;
  - le composant « .NET » demandé par Unreal.

## 3. Git
- Installer Git pour Windows, pour récupérer le code d'AtlasScape et,
  si nécessaire, les sources d'Unreal.

## 4. SDK Emscripten (compilation vers le navigateur)
Dans un terminal :
```bash
cd D:\
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
emsdk install <version-demandée-par-Epic>
emsdk activate <version-demandée-par-Epic>
```
Une source indique la version **6.0.10**. À vérifier dans la doc Epic.

## 5. Chrome
- Chrome à jour.
- Vérifier WebGPU : ouvrir `chrome://gpu` et chercher « WebGPU: Hardware accelerated ».

## 6. Unreal Engine 5.9
- **Version Launcher** : essayer d'abord avec elle.
- Si la plateforme **Web** n'apparaît pas dans le menu Platforms, il faudra la
  **version source** :
  - lier son compte Epic à GitHub ;
  - cloner `EpicGames/UnrealEngine` (branche 5.9) ;
  - lancer `Setup.bat` puis `GenerateProjectFiles.bat` ;
  - compiler.

## 7. Test minimal (étape 0)
1. Créer un projet **C++** vide nommé `AtlasScape` dans `D:\AtlasScape\Unreal`.
2. Menu **Platforms → Web → Package Project**.
3. Servir le dossier généré avec un petit serveur local, puis l'ouvrir dans Chrome.
4. Noter les erreurs éventuelles et les envoyer à Claude.
