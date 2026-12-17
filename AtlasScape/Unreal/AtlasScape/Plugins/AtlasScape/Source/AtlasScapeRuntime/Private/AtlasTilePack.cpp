// AtlasScape - tile pack loader
#include "AtlasTilePack.h"

#include "AtlasGeo.h"
#include "AtlasGlb.h"
#include "AtlasSite.h"

#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "ImageUtils.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogAtlasScape, Log, All);

namespace
{
	FString BytesToString(const TArray<uint8>& Bytes)
	{
		const FUTF8ToTCHAR Conv(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
		return FString(Conv.Length(), Conv.Get());
	}

	const TCHAR* FrenchClutterName(int32 Code)
	{
		switch (Code)
		{
		case 10: return TEXT("Arbres / foret");
		case 20: return TEXT("Broussailles");
		case 30: return TEXT("Prairie");
		case 40: return TEXT("Cultures");
		case 50: return TEXT("Bati");
		case 60: return TEXT("Sol nu");
		case 70: return TEXT("Neige");
		case 80: return TEXT("Eau");
		case 90: return TEXT("Zone humide");
		case 95: return TEXT("Mangrove");
		case 100: return TEXT("Mousses");
		default: return nullptr;
		}
	}
}

AAtlasTilePack::AAtlasTilePack()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	SiteClass = AAtlasSite::StaticClass();
}

// ------------------------------------------------------------------ files

FString AAtlasTilePack::DiskPath(const FString& Rel) const
{
	return FPaths::Combine(FPaths::ProjectContentDir(), PackDirectory, Rel);
}

void AAtlasTilePack::ReadFileAsync(const FString& Rel, TFunction<void(bool, const TArray<uint8>&)> Done)
{
	TArray<uint8> Bytes;
	if (FFileHelper::LoadFileToArray(Bytes, *DiskPath(Rel), FILEREAD_Silent))
	{
		Done(true, Bytes);
		return;
	}
	if (BaseUrl.IsEmpty())
	{
		UE_LOG(LogAtlasScape, Warning, TEXT("File not found: %s"), *DiskPath(Rel));
		Done(false, Bytes);
		return;
	}
	// Fallback: HTTP (e.g. a local server when the packaged build has no files).
	FString Url = BaseUrl;
	if (!Url.EndsWith(TEXT("/"))) { Url += TEXT("/"); }
	Url += Rel;
	bWaitingHttp = true;
	TWeakObjectPtr<AAtlasTilePack> Weak(this);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(Url);
	Req->SetVerb(TEXT("GET"));
	Req->OnProcessRequestComplete().BindLambda(
		[Weak, Done, Url](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
		{
			if (!Weak.IsValid()) { return; }
			Weak->bWaitingHttp = false;
			const bool bGood = bOk && Resp.IsValid() && Resp->GetResponseCode() == 200;
			if (!bGood) { UE_LOG(LogAtlasScape, Warning, TEXT("HTTP failed: %s"), *Url); }
			static const TArray<uint8> Empty;
			Done(bGood, bGood ? Resp->GetContent() : Empty);
		});
	Req->ProcessRequest();
}

// ------------------------------------------------------------------ loading

void AAtlasTilePack::BeginPlay()
{
	Super::BeginPlay();
	StartLoading();
}

void AAtlasTilePack::StartLoading()
{
	bStarted = true;
	Status = TEXT("Lecture de georef.json");
	ReadFileAsync(TEXT("georef.json"), [this](bool bOk, const TArray<uint8>& Bytes)
	{
		if (bOk) { OnGeoref(Bytes); }
		else { Status = FString::Printf(TEXT("georef.json introuvable dans Content/%s"), *PackDirectory); }
	});
}

void AAtlasTilePack::OnGeoref(const TArray<uint8>& Bytes)
{
	TSharedPtr<FJsonObject> J;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(BytesToString(Bytes)), J) || !J.IsValid())
	{
		Status = TEXT("georef.json invalide");
		return;
	}
	const TSharedPtr<FJsonObject> O = J->GetObjectField(TEXT("origin_wgs84"));
	const TSharedPtr<FJsonObject> P = J->GetObjectField(TEXT("projection"));
	OriginLatitude = O->GetNumberField(TEXT("lat"));
	OriginLongitude = O->GetNumberField(TEXT("lon"));
	UtmZone = static_cast<int32>(P->GetNumberField(TEXT("zone")));
	bUtmNorth = P->GetStringField(TEXT("hemisphere")) != TEXT("S");
	OriginEasting = P->GetNumberField(TEXT("origin_easting"));
	OriginNorthing = P->GetNumberField(TEXT("origin_northing"));
	TileSizeM = J->GetNumberField(TEXT("tile_size_m"));
	TerrainStepM = J->GetNumberField(TEXT("terrain_step_m"));

	const TArray<TSharedPtr<FJsonValue>>* Sources;
	if (J->TryGetArrayField(TEXT("sources"), Sources))
	{
		TArray<FString> Parts;
		for (const TSharedPtr<FJsonValue>& S : *Sources) { Parts.Add(S->AsString()); }
		Attribution = FString::Join(Parts, TEXT(" | "));
	}

	Tiles.Reset();
	Queue.Reset();
	PackMinE = PackMinN = TNumericLimits<double>::Max();
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("tiles")))
	{
		const TSharedPtr<FJsonObject> T = V->AsObject();
		FTile Tile;
		Tile.Name = T->GetStringField(TEXT("name"));
		Tile.MinE = T->GetNumberField(TEXT("min_e"));
		Tile.MinN = T->GetNumberField(TEXT("min_n"));
		Tile.SizeM = T->GetNumberField(TEXT("size_m"));
		Tile.TerrainFile = T->GetStringField(TEXT("terrain"));
		T->TryGetStringField(TEXT("buildings"), Tile.BuildingsFile);
		Tile.GridN = FMath::RoundToInt(Tile.SizeM / TerrainStepM) + 1;
		PackMinE = FMath::Min(PackMinE, Tile.MinE);
		PackMinN = FMath::Min(PackMinN, Tile.MinN);
		Tiles.Add(Tile);
	}
	TilesPerSide = FMath::RoundToInt(FMath::Sqrt(static_cast<float>(Tiles.Num())));
	// Terrain first (the sites need the ground), buildings after.
	for (int32 i = 0; i < Tiles.Num(); ++i) { Queue.Add({Tiles[i].TerrainFile, i, true}); }
	if (bLoadBuildings)
	{
		for (int32 i = 0; i < Tiles.Num(); ++i)
		{
			if (!Tiles[i].BuildingsFile.IsEmpty()) { Queue.Add({Tiles[i].BuildingsFile, i, false}); }
		}
	}
	TotalFiles = Queue.Num();
	DoneFiles = 0;

	const TSharedPtr<FJsonObject>* C;
	if (J->TryGetObjectField(TEXT("clutter"), C))
	{
		ClutterMinE = (*C)->GetNumberField(TEXT("min_e"));
		ClutterMinN = (*C)->GetNumberField(TEXT("min_n"));
		ClutterRes = (*C)->GetNumberField(TEXT("res_m"));
		const TSharedPtr<FJsonObject>* Classes;
		if ((*C)->TryGetObjectField(TEXT("classes"), Classes))
		{
			for (const auto& KV : (*Classes)->Values) { ClutterNames.Add(FCString::Atoi(*KV.Key), KV.Value->AsString()); }
		}
		const FString File = (*C)->GetStringField(TEXT("file"));
		ReadFileAsync(File, [this](bool bOk, const TArray<uint8>& B) { if (bOk) { OnClutter(B); } });
	}
	Status = FString::Printf(TEXT("Chargement de %d fichiers"), TotalFiles);
}

void AAtlasTilePack::OnClutter(const TArray<uint8>& Bytes)
{
	IImageWrapperModule& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
	TSharedPtr<IImageWrapper> W = Module.CreateImageWrapper(EImageFormat::PNG);
	TArray<uint8> Raw;
	if (W.IsValid() && W->SetCompressed(Bytes.GetData(), Bytes.Num()) && W->GetRaw(ERGBFormat::Gray, 8, Raw))
	{
		ClutterCols = static_cast<int32>(W->GetWidth());
		ClutterRows = static_cast<int32>(W->GetHeight());
		ClutterCodes = MoveTemp(Raw);
	}
}

UMaterialInterface* AAtlasTilePack::ResolveMaterial(UMaterialInterface* Explicit, const TCHAR* DefaultPath) const
{
	if (Explicit) { return Explicit; }
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, DefaultPath, nullptr, LOAD_NoWarn | LOAD_Quiet)) { return M; }
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void AAtlasTilePack::OnTileFile(const FPendingFile& File, const TArray<uint8>& Bytes)
{
	FAtlasMeshData Data;
	FString Error;
	if (!AtlasLoadGlb(Bytes, Data, Error))
	{
		UE_LOG(LogAtlasScape, Warning, TEXT("%s: %s"), *File.RelPath, *Error);
		return;
	}
	if (bFlipWinding)
	{
		for (int32 i = 0; i + 2 < Data.Indices.Num(); i += 3) { Swap(Data.Indices[i + 1], Data.Indices[i + 2]); }
	}
	FTile& Tile = Tiles[File.TileIndex];
	if (File.bTerrain && Data.HeightsM.Num() == Tile.GridN * Tile.GridN) { Tile.HeightsM = Data.HeightsM; }

	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(!File.bTerrain);
	Mesh->RegisterComponent();
	Mesh->CreateMeshSection_LinearColor(0, Data.Positions, Data.Indices, Data.Normals, Data.UVs,
		TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);

	if (File.bTerrain)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(
			ResolveMaterial(TerrainMaterial, TEXT("/Game/AtlasScape/M_AtlasTerrain.M_AtlasTerrain")), Mesh);
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), TerrainFallbackColor);
			if (Data.ImagePng.Num() > 0)
			{
				if (UTexture2D* Tex = FImageUtils::ImportBufferAsTexture2D(Data.ImagePng))
				{
					Tex->SRGB = true;
					Tex->UpdateResource();
					Mid->SetTextureParameterValue(TEXT("BaseMap"), Tex);
				}
			}
			Mesh->SetMaterial(0, Mid);
		}
	}
	else
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(
			ResolveMaterial(BuildingMaterial, TEXT("/Game/AtlasScape/M_AtlasBuilding.M_AtlasBuilding")), Mesh);
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), BuildingColor);
			Mesh->SetMaterial(0, Mid);
		}
	}
	Meshes.Add(Mesh);
}

void AAtlasTilePack::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStarted || bLoaded || bWaitingHttp || TotalFiles == 0) { return; }
	if (Queue.Num() > 0)
	{
		// One file per frame keeps the application responsive while loading.
		const FPendingFile File = Queue[0];
		Queue.RemoveAt(0);
		ReadFileAsync(File.RelPath, [this, File](bool bOk, const TArray<uint8>& Bytes)
		{
			if (bOk) { OnTileFile(File, Bytes); }
			++DoneFiles;
			Status = FString::Printf(TEXT("Chargement %d / %d"), DoneFiles, TotalFiles);
		});
		return;
	}
	bLoaded = true;
	Status = FString::Printf(TEXT("Carte chargee : %d tuiles"), Tiles.Num());
	if (bLoadSites && !SitesFile.IsEmpty())
	{
		ReadFileAsync(SitesFile, [this](bool bOk, const TArray<uint8>& Bytes) { if (bOk) { OnSites(Bytes); } });
	}
}

void AAtlasTilePack::OnSites(const TArray<uint8>& Bytes)
{
	TArray<FString> Lines;
	BytesToString(Bytes).ParseIntoArrayLines(Lines);
	TArray<FString> Header;
	TArray<FString> Order;
	int32 Outside = 0;

	struct FRow { TArray<FString> F; };
	TArray<FRow> Rows;
	for (FString Line : Lines)
	{
		Line.TrimStartAndEndInline();
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) { continue; }
		TArray<FString> F;
		Line.ParseIntoArray(F, Line.Contains(TEXT(";")) ? TEXT(";") : TEXT(","), false);
		for (FString& S : F) { S.TrimStartAndEndInline(); }
		if (Header.Num() == 0) { for (FString& H : F) { Header.Add(H.ToLower()); } continue; }
		Rows.Add({F});
	}
	auto Col = [&Header](const FRow& R, const TCHAR* Name) -> FString
	{
		const int32 I = Header.IndexOfByKey(FString(Name));
		return (I != INDEX_NONE && R.F.IsValidIndex(I)) ? R.F[I] : FString();
	};
	auto Num = [&Col](const FRow& R, const TCHAR* Name, double Def)
	{
		const FString S = Col(R, Name).Replace(TEXT(","), TEXT("."));
		return S.IsEmpty() ? Def : FCString::Atod(*S);
	};

	// Group sectors by site.
	TMap<FString, TArray<int32>> Groups;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const FString Id = Col(Rows[i], TEXT("site"));
		if (Id.IsEmpty()) { continue; }
		if (!Groups.Contains(Id)) { Order.Add(Id); }
		Groups.FindOrAdd(Id).Add(i);
	}
	UWorld* World = GetWorld();
	for (const FString& Id : Order)
	{
		const FRow& First = Rows[Groups[Id][0]];
		const double Lat = Num(First, TEXT("lat"), 0), Lon = Num(First, TEXT("lon"), 0);
		double E, N;
		AtlasGeo::LatLonToUtm(Lat, Lon, UtmZone, E, N);
		double Ground = 0;
		if (!HeightAtLocal(E - OriginEasting, N - OriginNorthing, Ground)) { ++Outside; continue; }

		const FTransform Xf(GeoToWorld(Lat, Lon, Ground));
		AAtlasSite* Site = World->SpawnActorDeferred<AAtlasSite>(SiteClass ? SiteClass.Get() : AAtlasSite::StaticClass(), Xf,
			this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Site) { continue; }
		Site->SiteId = Id;
		Site->Latitude = Lat;
		Site->Longitude = Lon;
		Site->GroundAltitudeM = static_cast<float>(Ground);
		Site->MastHeightM = static_cast<float>(Num(First, TEXT("height_m"), 30));
		Site->VisualScale = SiteVisualScale;
		for (int32 RowIndex : Groups[Id])
		{
			const FRow& R = Rows[RowIndex];
			FAtlasSector S;
			S.Name = Col(R, TEXT("sector"));
			S.AzimuthDeg = static_cast<float>(Num(R, TEXT("azimuth_deg"), 0));
			S.MechTiltDeg = static_cast<float>(Num(R, TEXT("mech_tilt_deg"), 0));
			S.ElecTiltDeg = static_cast<float>(Num(R, TEXT("elec_tilt_deg"), 0));
			S.FreqMHz = static_cast<float>(Num(R, TEXT("freq_mhz"), 1800));
			S.PilotPowerDbm = static_cast<float>(Num(R, TEXT("pilot_power_dbm"), 15.2));
			const FString Ant = Col(R, TEXT("antenna"));
			if (!Ant.IsEmpty()) { S.Antenna = Ant; }
			Site->Sectors.Add(S);
		}
		Site->FinishSpawning(Xf);
		SiteActors.Add(Site);
	}
	Status = FString::Printf(TEXT("Carte chargee : %d tuiles, %d sites (%d hors zone)"), Tiles.Num(), SiteActors.Num(), Outside);
}

// ------------------------------------------------------------------ queries

TArray<AAtlasSite*> AAtlasTilePack::GetSites() const
{
	TArray<AAtlasSite*> Out;
	for (const TObjectPtr<AAtlasSite>& S : SiteActors) { if (S) { Out.Add(S.Get()); } }
	return Out;
}

float AAtlasTilePack::GetLoadProgress() const
{
	return TotalFiles > 0 ? static_cast<float>(DoneFiles) / TotalFiles : 0.f;
}

FVector AAtlasTilePack::GetPackCenterWorld() const
{
	double Alt = 0;
	const FVector C = GetActorLocation();
	GroundAltitudeAt(C, Alt);
	return FVector(C.X, C.Y, GetActorLocation().Z + Alt * 100.0);
}

void AAtlasTilePack::WorldToLocalM(const FVector& World, double& E, double& N) const
{
	const FVector L = World - GetActorLocation();
	E = L.X / 100.0;
	N = -L.Y / 100.0;
}

FVector AAtlasTilePack::GeoToWorld(double Latitude, double Longitude, double AltitudeM) const
{
	double E, N;
	AtlasGeo::LatLonToUtm(Latitude, Longitude, UtmZone, E, N);
	return GetActorLocation() + FVector((E - OriginEasting) * 100.0, -(N - OriginNorthing) * 100.0, AltitudeM * 100.0);
}

void AAtlasTilePack::WorldToUtm(const FVector& World, double& Easting, double& Northing) const
{
	double E, N;
	WorldToLocalM(World, E, N);
	Easting = OriginEasting + E;
	Northing = OriginNorthing + N;
}

void AAtlasTilePack::WorldToGeo(const FVector& World, double& Latitude, double& Longitude, double& AltitudeM) const
{
	double E, N;
	WorldToUtm(World, E, N);
	AtlasGeo::UtmToLatLon(E, N, UtmZone, bUtmNorth, Latitude, Longitude);
	AltitudeM = (World.Z - GetActorLocation().Z) / 100.0;
}

bool AAtlasTilePack::HeightAtLocal(double E, double N, double& OutAlt) const
{
	if (Tiles.Num() == 0 || TileSizeM <= 0) { return false; }
	for (const FTile& T : Tiles)
	{
		if (E < T.MinE || N < T.MinN || E > T.MinE + T.SizeM || N > T.MinN + T.SizeM || T.HeightsM.Num() == 0) { continue; }
		const double Fx = FMath::Clamp((E - T.MinE) / TerrainStepM, 0.0, T.GridN - 1.001);
		const double Fy = FMath::Clamp((N - T.MinN) / TerrainStepM, 0.0, T.GridN - 1.001);
		const int32 I = static_cast<int32>(Fx), J = static_cast<int32>(Fy);
		const double Tx = Fx - I, Ty = Fy - J;
		auto H = [&T](int32 X, int32 Y) { return static_cast<double>(T.HeightsM[Y * T.GridN + X]); };
		OutAlt = (H(I, J) * (1 - Tx) + H(I + 1, J) * Tx) * (1 - Ty) + (H(I, J + 1) * (1 - Tx) + H(I + 1, J + 1) * Tx) * Ty;
		return true;
	}
	return false;
}

bool AAtlasTilePack::GroundAltitudeAt(const FVector& World, double& AltitudeM) const
{
	double E, N;
	WorldToLocalM(World, E, N);
	return HeightAtLocal(E, N, AltitudeM);
}

int32 AAtlasTilePack::ClutterAt(const FVector& World) const
{
	if (ClutterCodes.Num() == 0) { return 0; }
	double E, N;
	WorldToLocalM(World, E, N);
	const int32 C = FMath::FloorToInt((E - ClutterMinE) / ClutterRes);
	const int32 R = FMath::FloorToInt((ClutterMinN + ClutterRows * ClutterRes - N) / ClutterRes);  // row 0 = north
	if (C < 0 || R < 0 || C >= ClutterCols || R >= ClutterRows) { return 0; }
	return ClutterCodes[R * ClutterCols + C];
}

FString AAtlasTilePack::ClutterName(int32 Code) const
{
	if (const TCHAR* Fr = FrenchClutterName(Code)) { return Fr; }
	if (const FString* Name = ClutterNames.Find(Code)) { return *Name; }
	return Code == 0 ? FString(TEXT("-")) : FString::FromInt(Code);
}

bool AAtlasTilePack::RaycastTerrain(const FVector& Start, const FVector& Direction, FVector& OutHit) const
{
	const FVector Dir = Direction.GetSafeNormal();
	if (Dir.IsNearlyZero()) { return false; }
	const double Base = GetActorLocation().Z;
	auto Above = [&](const FVector& P, bool& bKnown) -> double
	{
		double G = 0;
		bKnown = GroundAltitudeAt(P, G);
		return (P.Z - Base) / 100.0 - G;  // metres above ground
	};
	double T = 0, PrevT = 0;
	constexpr double MaxDistance = 6.0e6;  // 60 km
	for (int32 It = 0; It < 4000 && T < MaxDistance; ++It)
	{
		bool bKnown;
		const double H = Above(Start + Dir * T, bKnown);
		if (bKnown && H <= 0.0)
		{
			double Lo = PrevT, Hi = T;  // refine the crossing
			for (int32 k = 0; k < 20; ++k)
			{
				const double Mid = 0.5 * (Lo + Hi);
				bool bK;
				if (Above(Start + Dir * Mid, bK) > 0.0 || !bK) { Lo = Mid; } else { Hi = Mid; }
			}
			OutHit = Start + Dir * Hi;
			return true;
		}
		PrevT = T;
		T += bKnown ? FMath::Clamp(H * 100.0 * 0.5, 200.0, 50000.0) : 20000.0;
	}
	return false;
}
