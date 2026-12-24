#include "WorldEditorMenu.h"
#include "MapCalibrationPreview.h"
#include "Calibration/MapCalibrationConstants.h"
#include "Calibration/MapCalibrationSubsystem.h"
#include "Storage/WorldStorage.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraTypes.h"
#include "Engine/EngineTypes.h"
#include "Camera/CameraComponent.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#endif

void UWorldEditorMenu::NativeOnInitialized() {
	Super::NativeOnInitialized();
	MapPreview->Changed.BindUObject(this, &UWorldEditorMenu::RefreshCalibrationForm);
	WidthInput->OnTextChanged.AddDynamic(this, &UWorldEditorMenu::OnDimensionChanged);
	HeightInput->OnTextChanged.AddDynamic(this, &UWorldEditorMenu::OnDimensionChanged);
	OpenWorldMenu();
}

void UWorldEditorMenu::SetMenuMode(int32 MenuMode) {
	EditorVisibilityChanged(MenuMode == WorldMenuMode::Scene);
	MainPanel->SetVisibility(MenuMode == WorldMenuMode::WorldList ? ESlateVisibility::Visible
																  : ESlateVisibility::Collapsed);
	SetupPanel->SetVisibility(MenuMode == WorldMenuMode::Calibration ? ESlateVisibility::Visible
																	 : ESlateVisibility::Collapsed);
	BackButton->SetVisibility(MenuMode == WorldMenuMode::Scene ? ESlateVisibility::Visible
															   : ESlateVisibility::Collapsed);
}

void UWorldEditorMenu::SetStatusMessage(const FString& Status) {
	StatusText->SetText(FText::FromString(Status));
	HintText->SetText(FText::FromString(Status));
}

void UWorldEditorMenu::OpenWorldMenu() {
	SetMenuMode(WorldMenuMode::WorldList);
	MapComboBox->ClearOptions();
	TArray<FString> WorldDirs;
	const FString Pattern = WorldStorage::Root() / (FString(WorldStorage::FolderPrefix) + TEXT("*"));
	IFileManager::Get().FindFiles(WorldDirs, *Pattern, false, true);
	WorldDirs.Sort();

	for (const FString& Dir : WorldDirs) {
		const FString Key = Dir.Mid(WorldStorage::PrefixLength);
		if (WorldStorage::IsValidWorldName(Key) &&
			WorldStorage::Recover(WorldStorage::Folder(Key)) && // check if recover possible before show
			FPaths::FileExists(WorldStorage::Folder(Key) / TEXT("world.yaml")))
			MapComboBox->AddOption(Key);
	}
	const auto* WorldState = GetWorld()->GetSubsystem<UMapCalibrationSubsystem>();
	const FString SelectedWorldName = WorldState ? WorldState->ActiveWorldName : FString();

	if (MapComboBox->GetOptionCount() > 0) {
		MapComboBox->SetSelectedOption(MapComboBox->FindOptionIndex(SelectedWorldName) >= 0
										   ? SelectedWorldName
										   : MapComboBox->GetOptionAtIndex(0));
		SetStatusMessage(TEXT("Open the World or create a new one."));
	} else
		SetStatusMessage(TEXT("Enter the World name and choose a PNG."));
}

void UWorldEditorMenu::OnDimensionChanged(const FText& Value) { RefreshCalibrationForm(); }

void UWorldEditorMenu::RefreshCalibrationForm() {
	auto& CalibrationDraft = MapPreview->Draft;
	CalibrationDraft.WidthMeters = MapCalibrationUtils::ParseDimension(WidthInput->GetText().ToString());
	CalibrationDraft.HeightMeters = MapCalibrationUtils::ParseDimension(HeightInput->GetText().ToString());
	ApplyButton->SetIsEnabled(CalibrationDraft.IsReady() && MapPreview->Picture != nullptr);
	MapPreview->InvalidateLayoutAndVolatility();

	if (CalibrationDraft.WidthMeters <= 0 || CalibrationDraft.HeightMeters <= 0)
		SetStatusMessage(
			FString::Printf(TEXT("Enter the sizes in Meters from 0 to %.0f."), MapUnits::MaxDimensionMeters));
	else if (CalibrationDraft.OriginIndex < 0)
		SetStatusMessage(TEXT("Choose the Coordinate's Center."));
	else if (CalibrationDraft.XAxisDirection < 0)
		SetStatusMessage(TEXT("Choose the directions +X."));
	else if (CalibrationDraft.YAxisDirection < 0)
		SetStatusMessage(TEXT("Choose the direction +Y."));
	else
		SetStatusMessage(TEXT("Can be applied. Click on a point will reset the axes."));
}

void UWorldEditorMenu::ShowCalibrationForm() {
	const auto CalibrationSnapshot = MapPreview->Draft;
	WidthInput->SetText(FText::FromString(
		bEditingExistingWorld ? FString::SanitizeFloat(CalibrationSnapshot.WidthMeters, MapUnits::MinFractionalDigits)
							  : FString()));
	HeightInput->SetText(FText::FromString(
		bEditingExistingWorld ? FString::SanitizeFloat(CalibrationSnapshot.HeightMeters, MapUnits::MinFractionalDigits)
							  : FString()));
	SetMenuMode(WorldMenuMode::Calibration);
	RefreshCalibrationForm();
}

void UWorldEditorMenu::ChooseMapImage() {
#if WITH_EDITOR
	const FString Key = WorldNameInput->GetText().ToString().TrimStartAndEnd();
	if (!WorldStorage::IsValidWorldName(Key)) {
		SetStatusMessage(FString::Printf(TEXT(" Enter the World name: %d-%d Sybols A-Z, a-z, 0-9, _ or -."),
										 WorldStorage::MinNameLength,
										 WorldStorage::MaxNameLength));
		return;
	}
	if (IFileManager::Get().DirectoryExists(*WorldStorage::Folder(Key))) {
		SetStatusMessage(TEXT("Name is already taken. Open the existing world or change the name."));
		return;
	}
	auto* Desktop = FDesktopPlatformModule::Get();
	if (!Desktop) {
		SetStatusMessage(TEXT("File's dialog are nor avaliable."));
		return;
	}
	TArray<FString> Files;
	const FString StartDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Data/ECWM/lidarMaps"));
	if (!Desktop->OpenFileDialog(
			nullptr, TEXT("Choose PNG"), StartDir, TEXT(""), TEXT("PNG (*.png)|*.png"), 0, Files) ||
		Files.IsEmpty())
		return;
	PngBytes.Reset();
	if (!FFileHelper::LoadFileToArray(PngBytes, *Files[0])) {
		SetStatusMessage(TEXT("Unable to read the file."));
		return;
	}
	UTexture2D* SelectedMapTexture = WorldStorage::DecodePng(PngBytes);
	if (!SelectedMapTexture) {
		SetStatusMessage(FString::Printf(
			TEXT("You should use PNG with max size: %d x %d."), MapPng::MaxSidePixels, MapPng::MaxSidePixels));
		return;
	}
	bEditingExistingWorld = false;
	WorldName = Key;
	MapPreview->Picture = SelectedMapTexture;
	MapPreview->Draft = FMapCalibration{};
	ShowCalibrationForm();
#else
	SetStatusMessage(TEXT("File selection is availiable in Unreal Engine editor."));
#endif
}

void UWorldEditorMenu::OpenSavedWorld() {
	const FString Key = MapComboBox->GetSelectedOption();
	FMapCalibration LoadedCalibration;
	UTexture2D* SelectedMapTexture = nullptr;
	if (!WorldStorage::LoadWorldMap(Key, LoadedCalibration, SelectedMapTexture)) {
		SetStatusMessage(TEXT("Check the choice of world.yaml and map.png."));
		return;
	}
	ActivateWorldMap(Key, LoadedCalibration, SelectedMapTexture, false);
}

void UWorldEditorMenu::EditMapCalibration() {
	const FString Key = MapComboBox->GetSelectedOption();
	FMapCalibration LoadedCalibration;
	UTexture2D* SelectedMapTexture = nullptr;
	if (!WorldStorage::LoadWorldMap(Key, LoadedCalibration, SelectedMapTexture)) {
		SetStatusMessage(TEXT("Choose the correct world."));
		return;
	}
	PngBytes.Reset();
	WorldName = Key;
	bEditingExistingWorld = true;
	MapPreview->Picture = SelectedMapTexture;
	MapPreview->Draft = LoadedCalibration;
	ShowCalibrationForm();
}

void UWorldEditorMenu::ApplyMapCalibration() {
	RefreshCalibrationForm();
	if (MapPreview->Draft.IsReady() && MapPreview->Picture)
		ActivateWorldMap(WorldName, MapPreview->Draft, MapPreview->Picture.Get(), true);
}

void UWorldEditorMenu::CancelMapCalibration() {
	MapPreview->Picture = nullptr;
	PngBytes.Reset();
	OpenWorldMenu();
}

bool UWorldEditorMenu::ActivateWorldMap(const FString& Name,
										const FMapCalibration& MapSettings,
										UTexture2D* Image,
										bool bWrite) {
	APlayerController* PlayerController = GetOwningPlayer();

	if (!PlayerController || !Image || !MapSettings.IsReady()) {
		SetStatusMessage(TEXT("There is no player or data."));
		return false;
	}
	AStaticMeshActor* MapSurfaceActor = nullptr;
	ACameraActor* View = nullptr;
	int32 SurfaceCount = 0, Views = 0;

	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		if (It->ActorHasTag(TEXT("MapSurface"))) {
			MapSurfaceActor = *It;
			SurfaceCount++;
		}
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
		if (It->ActorHasTag(TEXT("MapOverviewCamera"))) {
			View = *It;
			Views++;
		}
	if (SurfaceCount != MapView::RequiredActorCount || Views != MapView::RequiredActorCount) {
		SetStatusMessage(TEXT("You need exact one MapSurface and one MapOverviewCamera. Check Actor Tags."));
		return false;
	}

	auto* Mesh = MapSurfaceActor->GetStaticMeshComponent();
	auto* Cam = View->GetCameraComponent();

	if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->GetMaterial(MapView::SurfaceMaterialSlot) || !Cam) {
		SetStatusMessage(TEXT("Check Plane, material and camera."));
		return false;
	}
	int32 ViewportX = 0, ViewportY = 0;
	PlayerController->GetViewportSize(ViewportX, ViewportY);

	if (ViewportX <= 0 || ViewportY <= 0) {
		SetStatusMessage(TEXT("No Game Window."));
		return false;
	}

	if (!MapMaterialInst)
		MapMaterialInst = UMaterialInstanceDynamic::Create(Mesh->GetMaterial(MapView::SurfaceMaterialSlot), this);
	if (!MapMaterialInst) {
		SetStatusMessage(TEXT("Material is not created."));
		return false;
	}
	auto* Calibration = GetWorld()->GetSubsystem<UMapCalibrationSubsystem>();
	if (!Calibration) {
		SetStatusMessage(TEXT("Map status is not avaliable."));
		return false;
	}
	if (bWrite && !WorldStorage::Save(Name, MapSettings, PngBytes, bEditingExistingWorld)) {
		SetStatusMessage(TEXT("Save is not created. Check the cataloge and entities.yaml."));
		return false;
	}

	Calibration->ActiveCalibration = MapSettings;
	Calibration->ActiveWorldName = Name;
	ActivatedMapTexture = Image;
	MapMaterialInst->SetTextureParameterValue(TEXT("MapTexture"), Image);
	MapMaterialInst->SetScalarParameterValue(TEXT("WidthCm"),
											 float(MapSettings.WidthMeters * MapUnits::CentimetersPerMeter));
	MapMaterialInst->SetScalarParameterValue(TEXT("HeightCm"),
											 float(MapSettings.HeightMeters * MapUnits::CentimetersPerMeter));
	Mesh->SetMaterial(MapView::SurfaceMaterialSlot, MapMaterialInst);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector2D CenterOffsetMeters =
		MapSettings.OffsetInMetersAt(FVector2D(CalibrationLayout::CenterFraction, CalibrationLayout::CenterFraction));
	const FVector Center(
		-CenterOffsetMeters.Y * MapUnits::CentimetersPerMeter, CenterOffsetMeters.X * MapUnits::CentimetersPerMeter, 0);
	MapSurfaceActor->SetActorLocationAndRotation(Center - FVector(0, 0, MapView::SurfaceOffsetCm),
												 FRotator::ZeroRotator);
	MapSurfaceActor->SetActorScale3D(FVector(MapSettings.HeightMeters, MapSettings.WidthMeters, 1));
	MapSurfaceActor->SetActorHiddenInGame(false);

	const double Ratio = double(ViewportX) / double(ViewportY);
	const double Span =
		MapView::FramedCentimetersPerMeter * FMath::Max(MapSettings.WidthMeters, MapSettings.HeightMeters * Ratio);
	View->SetActorLocationAndRotation(Center + FVector(0, 0, FMath::Max(MapView::MinimumCameraHeightCm, Span)),
									  FRotator(MapView::TopDownPitchDegrees, 0, 0));
	Cam->SetProjectionMode(ECameraProjectionMode::Orthographic);
	Cam->SetConstraintAspectRatio(false);
	Cam->bOverrideAspectRatioAxisConstraint = true;
	Cam->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);
	Cam->SetOrthoWidth(float(Span));
	PlayerController->SetViewTarget(View);

	if (bShowCalibrationGuides) {
		const FVector GuideOriginCm(0, 0, CalibrationDebug::HeightCm);
		DrawDebugSphere(GetWorld(),
						GuideOriginCm,
						CalibrationDebug::OriginRadiusCm,
						CalibrationDebug::SphereSegments,
						FColor::Yellow,
						false,
						CalibrationDebug::DurationSeconds);
		DrawDebugDirectionalArrow(
			GetWorld(),
			GuideOriginCm,
			GuideOriginCm + MapSettings.ConvertCoordinatesToUE(FVector(CalibrationDebug::AxisLengthMeters, 0, 0)),
			CalibrationDebug::ArrowSize,
			FColor::Red,
			false,
			CalibrationDebug::DurationSeconds,
			CalibrationDebug::DepthPriority,
			CalibrationDebug::ArrowThickness);
		DrawDebugDirectionalArrow(
			GetWorld(),
			GuideOriginCm,
			GuideOriginCm + MapSettings.ConvertCoordinatesToUE(FVector(0, CalibrationDebug::AxisLengthMeters, 0)),
			CalibrationDebug::ArrowSize,
			FColor::Green,
			false,
			CalibrationDebug::DurationSeconds,
			CalibrationDebug::DepthPriority,
			CalibrationDebug::ArrowThickness);

		const FVector SamplePositionMeters(
			CalibrationDebug::SampleXMeters, CalibrationDebug::SampleYMeters, CalibrationDebug::SampleZMeters);
		const FVector SampleWorldPosCm = MapSettings.ConvertCoordinatesToUE(SamplePositionMeters);
		UE_LOG(LogTemp,
			   Display,
			   TEXT("MapCalibration %s Center=%s UE=%s Back=%s"),
			   *Name,
			   *Center.ToString(),
			   *SampleWorldPosCm.ToString(),
			   *MapSettings.ConvertCoordinatesToYAML(SampleWorldPosCm).ToString());
	}
	SetMenuMode(WorldMenuMode::Scene);
	MapPreview->Picture = nullptr;
	PngBytes.Reset();

	return true;
}
