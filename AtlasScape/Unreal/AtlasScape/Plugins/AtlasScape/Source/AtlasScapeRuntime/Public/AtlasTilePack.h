// AtlasScape - loads an offline tile pack (terrain + map texture + grey-box buildings),
// provides the WGS84 <-> world conversion and spawns the radio sites.
//
// Unreal frame: X = East, Y = South, Z = Up, centimetres. The pack origin
// (georef.json) is at this actor's location; Z = 0 is sea level.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlasTilePack.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class AAtlasSite;

UCLASS()
class ATLASSCAPERUNTIME_API AAtlasTilePack : public AActor
{
	GENERATED_BODY()

public:
	AAtlasTilePack();

	// Folder of the tile pack, relative to the project's Content folder.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape") FString PackDirectory = TEXT("TilePack/alger");
	// Optional: base URL used when a file is not found on disk (e.g. http://localhost:8080/alger/).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape") FString BaseUrl;
	// Sites CSV, relative to PackDirectory (AtlasScape format, see samples/alger_demo/sites.csv).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape") FString SitesFile = TEXT("sites.csv");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape") bool bLoadBuildings = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape") bool bLoadSites = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape") TSubclassOf<AAtlasSite> SiteClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape") float SiteVisualScale = 6.f;

	// Terrain material: a Texture parameter named "BaseMap" (map texture). Unlit is fine: the relief shading is in the texture.
	// Left empty: /Game/AtlasScape/M_AtlasTerrain if it exists, else a plain colour.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape|Look") TObjectPtr<UMaterialInterface> TerrainMaterial;
	// Building material: a Vector parameter named "Color". Left empty: /Game/AtlasScape/M_AtlasBuilding, else the engine's BasicShapeMaterial.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape|Look") TObjectPtr<UMaterialInterface> BuildingMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape|Look") FLinearColor TerrainFallbackColor = FLinearColor(0.55f, 0.6f, 0.45f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape|Look") FLinearColor BuildingColor = FLinearColor(0.72f, 0.73f, 0.76f);
	// Set if faces show inside out after a change of engine version.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtlasScape|Look") bool bFlipWinding = false;

	// ---- georeference (read from georef.json)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AtlasScape|Georef") double OriginLatitude = 0.0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AtlasScape|Georef") double OriginLongitude = 0.0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AtlasScape|Georef") double OriginEasting = 0.0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AtlasScape|Georef") double OriginNorthing = 0.0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AtlasScape|Georef") int32 UtmZone = 31;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AtlasScape|Georef") bool bUtmNorth = true;

	UFUNCTION(BlueprintCallable, Category = "AtlasScape") FVector GeoToWorld(double Latitude, double Longitude, double AltitudeM) const;
	UFUNCTION(BlueprintCallable, Category = "AtlasScape") void WorldToGeo(const FVector& World, double& Latitude, double& Longitude, double& AltitudeM) const;
	UFUNCTION(BlueprintCallable, Category = "AtlasScape") void WorldToUtm(const FVector& World, double& Easting, double& Northing) const;
	// Ground altitude (m AMSL) under a world position, from the terrain tiles.
	UFUNCTION(BlueprintCallable, Category = "AtlasScape") bool GroundAltitudeAt(const FVector& World, double& AltitudeM) const;
	// Land-cover class under a world position (0 = unknown) and its name.
	UFUNCTION(BlueprintCallable, Category = "AtlasScape") int32 ClutterAt(const FVector& World) const;
	UFUNCTION(BlueprintCallable, Category = "AtlasScape") FString ClutterName(int32 Code) const;
	// Intersects a ray with the terrain (no collision needed). Returns false if it misses.
	UFUNCTION(BlueprintCallable, Category = "AtlasScape") bool RaycastTerrain(const FVector& Start, const FVector& Direction, FVector& OutHit) const;

	UFUNCTION(BlueprintPure, Category = "AtlasScape") bool IsLoaded() const { return bLoaded; }
	UFUNCTION(BlueprintPure, Category = "AtlasScape") float GetLoadProgress() const;
	UFUNCTION(BlueprintPure, Category = "AtlasScape") FString GetStatus() const { return Status; }
	UFUNCTION(BlueprintPure, Category = "AtlasScape") FString GetAttribution() const { return Attribution; }
	UFUNCTION(BlueprintPure, Category = "AtlasScape") TArray<AAtlasSite*> GetSites() const;
	UFUNCTION(BlueprintPure, Category = "AtlasScape") FVector GetPackCenterWorld() const;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FTile
	{
		FString Name, TerrainFile, BuildingsFile;
		double MinE = 0, MinN = 0, SizeM = 0;
		int32 GridN = 0;            // vertices per side
		TArray<float> HeightsM;     // GridN x GridN, row 0 = south
	};
	struct FPendingFile { FString RelPath; int32 TileIndex = -1; bool bTerrain = true; };

	TArray<FTile> Tiles;
	TArray<FPendingFile> Queue;
	int32 TotalFiles = 0, DoneFiles = 0;
	bool bWaitingHttp = false, bLoaded = false, bStarted = false;
	double TileSizeM = 2000, TerrainStepM = 30, PackMinE = 0, PackMinN = 0;
	int32 TilesPerSide = 0;
	FString Status = TEXT("Idle"), Attribution;

	TArray<uint8> ClutterCodes;
	int32 ClutterCols = 0, ClutterRows = 0;
	double ClutterMinE = 0, ClutterMinN = 0, ClutterRes = 10;
	TMap<int32, FString> ClutterNames;

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Meshes;
	UPROPERTY() TArray<TObjectPtr<AAtlasSite>> SiteActors;

	FString DiskPath(const FString& Rel) const;
	void ReadFileAsync(const FString& Rel, TFunction<void(bool, const TArray<uint8>&)> Done);
	void StartLoading();
	void OnGeoref(const TArray<uint8>& Bytes);
	void OnClutter(const TArray<uint8>& Bytes);
	void OnTileFile(const FPendingFile& File, const TArray<uint8>& Bytes);
	void OnSites(const TArray<uint8>& Bytes);
	UMaterialInterface* ResolveMaterial(UMaterialInterface* Explicit, const TCHAR* DefaultPath) const;
	// Local metres (east, north) of a world position, relative to the pack origin.
	void WorldToLocalM(const FVector& World, double& E, double& N) const;
	bool HeightAtLocal(double E, double N, double& OutAlt) const;
};
