#include "Scene/PlacementEditor.h"
#include "Storage/PlacementYaml.h"
#include "Library/ModelLibrary.h"
#include "Scene/PlacementGeometry.h"
#include "Calibration/MapCalibrationConstants.h"
#include "Calibration/MapCalibrationSubsystem.h"
#include "Storage/WorldStorage.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_EDITOR
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#endif

THIRD_PARTY_INCLUDES_START
#include <yaml-cpp/yaml.h>
THIRD_PARTY_INCLUDES_END

namespace PlacementFiles {

constexpr int32 FirstSuffix = 1;
constexpr int32 HistoryLimit = 20;

FString ReserveObjectName(const FString& Name, TSet<FString>& UsedNames) {
	FString CandidateName = Name;
	int32 Suffix = FirstSuffix;

	while (UsedNames.Contains(CandidateName)) {
		CandidateName = FString::Printf(TEXT("%s_%d"), *Name, Suffix);
		Suffix++;
	}

	UsedNames.Add(CandidateName);
	return CandidateName;
}

} // namespace PlacementFiles

namespace PlacementFiles {
} // namespace PlacementFiles

void APlacementEditor::BeginPlay() {
	Super::BeginPlay();
	GConfig->GetString(TEXT("SemanticWorld"), TEXT("Library"), LibraryPath, GGameUserSettingsIni);
	Scan();
}

bool APlacementEditor::Fail(const FString& Message) {
	WarningStatus = Message;
	UE_LOG(LogTemp, Warning, TEXT("Placement: %s"), *Message);
	return false;
}

bool APlacementEditor::Read(const FString& Path, bool bLocal, TArray<FPlacementItem>& Output) {
	using namespace PlacementFiles;
	Output.Reset();
	YAML::Node Data;

	if (!LoadYaml(Path, Data) || !Data["entities"].IsSequence()) return Fail(TEXT("Expected entities list"));
	TSet<FGuid> Seen;

	try {
		for (const YAML::Node& Entity : Data["entities"]) {
			if (!Entity.IsMap()) return Fail(TEXT("Invalid entity"));

			FPlacementItem Item = ReadYamlPlacementItem(Entity, bLocal);
			if (!IsValidPlacementTransformation(Item) || !Item.Id.IsValid() || Seen.Contains(Item.Id))
				return Fail(TEXT("Invalid values or id"));

			Seen.Add(Item.Id);
			Item.bMissingModel = Resolve(Item.ModelTypePath, false).IsEmpty();

			if (Item.bMissingCoordinates) Item.Warnings.Add(TEXT("MissingPosition"));
			if (Item.bMissingModel) Item.Warnings.Add(TEXT("MissingModel"));

			Output.Add(MoveTemp(Item));
		}
	} catch (const YAML::Exception& Error) {
		return Fail(UTF8_TO_TCHAR(Error.what()));
	}
	return true;
}

bool APlacementEditor::OpenActiveWorldArrangement() {
	bReady = false;
	YamlLinesPreview.Reset();
	SelectedId.Invalidate();
	auto* State = GetWorld()->GetSubsystem<UMapCalibrationSubsystem>();

	if (!State || !State->HasActiveCalibration()) return Fail(TEXT("Open a map first"));
	const FString NextFolder =
		FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SemanticWorlds") /
										  (FString(WorldStorage::FolderPrefix) + State->ActiveWorldName));

	if (WorldDirectory != NextFolder) History.Reset();
	WorldDirectory = NextFolder;
	PlacementFiles::DestroySet(Actors);
	ItemsInTheWorld.Reset();
	FString WorldText;
	TArray<FPlacementItem> Loaded;

	if (!WorldStorage::Recover(WorldDirectory) || !FFileHelper::LoadFileToString(WorldText, *(WorldDirectory / TEXT("world.yaml"))))
		return Fail(TEXT("Cannot recover the world"));
	if (!Read(WorldDirectory / TEXT("entities.yaml"), true, Loaded)) return false;

	return Publish(Loaded, false, false, State->ActiveCalibration, WorldText);
}

bool APlacementEditor::ChooseLayout() {
	YamlLinesPreview.Reset();
#if WITH_EDITOR
	auto* Desktop = FDesktopPlatformModule::Get();
	TArray<FString> Paths;

	if (bReady && Desktop &&
		Desktop->OpenFileDialog(nullptr,
								TEXT("Choose layout"),
								FPaths::ProjectDir(),
								TEXT(""),
								TEXT("YAML (*.yaml;*.yml)|*.yaml;*.yml"),
								0,
								Paths) &&
		!Paths.IsEmpty()) {
		TArray<FPlacementItem> Rows;
		if (!Read(Paths[0], false, Rows)) return false;
		YamlLinesPreview = MoveTemp(Rows);

		return true;
	}
#endif
	return Fail(TEXT("No layout selected"));
}

void APlacementEditor::CancelImportPreview() { YamlLinesPreview.Reset(); }

bool APlacementEditor::ApplyImport(const TArray<FGuid>& Checked, bool bReplace) {
	if (!bReady) return Fail(TEXT("No world"));
	TArray<FPlacementItem> Next;
	if (!bReplace) Next = ItemsInTheWorld;
	const int32 InitialCount = Next.Num();
	TSet<FString> Used;

	for (const auto& Item : Next)
		Used.Add(Item.ObjectName);
	for (auto Row : YamlLinesPreview) {
		if (!Checked.Contains(Row.Id)) continue;
		Row.ObjectName = PlacementFiles::ReserveObjectName(Row.ObjectName, Used);
		Next.Add(MoveTemp(Row));
	}

	if (Next.Num() == InitialCount) return Fail(TEXT("Select at least one row"));
	if (!Publish(Next, true, true, WorldCalibration, Settings)) return false;
	YamlLinesPreview.Reset();

	return true;
}

bool APlacementEditor::AddModel(const FString& ModelType, FVector PositionMeters, FVector ModelScale) {
	if (!bReady || !ModelTypes.Contains(ModelType)) return Fail(TEXT("Unknown type"));

	FPlacementItem Item;
	Item.Id = FGuid::NewGuid();
	Item.ModelTypePath = ModelType;
	Item.ModelLibraryGroup = FPaths::GetPath(ModelType);
	Item.PositionMeters = PositionMeters;
	Item.Scale = ModelScale;
	TSet<FString> Used;

	for (const auto& Existing : ItemsInTheWorld) {
		Used.Add(Existing.ObjectName);
	}
	Item.ObjectName = PlacementFiles::ReserveObjectName(FPaths::GetCleanFilename(ModelType), Used);
	Item.Label = Item.ObjectName;
	auto Next = ItemsInTheWorld;
	Next.Add(Item);
	const FGuid Previous = SelectedId;
	SelectedId = Item.Id;

	if (Publish(Next, true, true, WorldCalibration, Settings)) return true;
	SelectedId = Previous;

	return false;
}

bool APlacementEditor::Publish(TArray<FPlacementItem> Next,
							   bool bSave,
							   bool bRemember,
							   const FMapCalibration& NextMap,
							   const FString& NextSettings) {
	using namespace PlacementFiles;
	if (!NextMap.IsReady()) return Fail(TEXT("Invalid calibration"));
	const FPlacementSnapshot Previous{WorldCalibration, ItemsInTheWorld, Settings};
	WorldCalibration = NextMap;
	TMap<FGuid, TWeakObjectPtr<AActor>> Prepared;

	auto Abort = [&]() {
		WorldCalibration = Previous.MapCalibration;
		DestroySet(Prepared);
		return Fail(TEXT("Check model, permissions and YAML files"));
	};

	for (auto& Item : Next) {
		if (!IsValidPlacementTransformation(Item) || Prepared.Contains(Item.Id)) return Abort();
		AActor* Spawned = SpawnItem(Item, true);
		if (!Spawned) return Abort();
		Prepared.Add(Item.Id, Spawned);
	}

	if (bSave) {
		try {
			if (!WorldStorage::SavePair(WorldDirectory, PlacementItemsToYaml(Next), NextSettings)) return Abort();
		} catch (const YAML::Exception&) {
			return Abort();
		}
	}

	if (bRemember) {
		History.Add(Previous);
		if (History.Num() > HistoryLimit) History.RemoveAt(0);
	}

	DestroySet(Actors);
	Actors = MoveTemp(Prepared);
	ItemsInTheWorld = MoveTemp(Next);
	Settings = NextSettings;
	if (!Actors.Contains(SelectedId)) SelectedId.Invalidate();

	for (auto& Pair : Actors) {
		Pair.Value->SetActorHiddenInGame(false);
		Pair.Value->SetActorEnableCollision(true);
	}
	bReady = true;
	WarningStatus = FString::Printf(TEXT("Objects: %d"), ItemsInTheWorld.Num());
	Changed.Broadcast();

	return true;
}
