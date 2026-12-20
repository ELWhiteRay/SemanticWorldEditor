#include "MapCalibration.h"
#include "MapCalibrationConstants.h"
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
#include "HAL/PlatformFileManager.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"
#if WITH_EDITOR
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#endif
THIRD_PARTY_INCLUDES_START
#include <yaml-cpp/yaml.h>
THIRD_PARTY_INCLUDES_END

namespace MapCalibrationUtils {
// 0 top left, 1 top right, 2 bottom left, 3 bottom right, 4 center
const FVector2D OriginPoints[CalibrationLayout::OriginCount] =
	{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {CalibrationLayout::CenterFraction, CalibrationLayout::CenterFraction}};
// 0 right, 1 down, 2 left, 3 up
const FVector2D AxisDirections[CalibrationLayout::DirectionCount] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

struct FMapPreviewRect {
	FVector2D Start, Size;
	FVector2D Point(int32 Index) const { return Start + Size * OriginPoints[Index]; }
};

FMapPreviewRect GetPreviewRect(const FGeometry& Geometry, const UTexture2D* Texture) {
	const FVector2D Area(Geometry.GetLocalSize());
	const FVector2D Pixels(Texture->GetSizeX(), Texture->GetSizeY());
	const double FitScale = FMath::Max(0.0,
									   FMath::Min((Area.X - CalibrationLayout::TotalPadding) / Pixels.X,
												  (Area.Y - CalibrationLayout::TotalPadding) / Pixels.Y));
	const FVector2D Size = Pixels * FitScale;
	return {(Area - Size) * CalibrationLayout::CenterFraction, Size};
}

bool IsValidDimension(double DimesionMeters) {
	return FMath::IsFinite(DimesionMeters) && DimesionMeters > 0.0 && DimesionMeters <= MapUnits::MaxDimensionMeters;
}
} // namespace MapCalibrationUtils

bool FMapCalibration::IsReady() const {
	return MapCalibrationUtils::IsValidDimension(WidthMeters) && MapCalibrationUtils::IsValidDimension(HeightMeters) &&
		   OriginIndex >= 0 && OriginIndex < CalibrationLayout::OriginCount && XAxisDirection >= 0 &&
		   XAxisDirection < CalibrationLayout::DirectionCount && YAxisDirection >= 0 &&
		   YAxisDirection < CalibrationLayout::DirectionCount &&
		   (XAxisDirection % CalibrationLayout::AxisOrientationCount !=
			YAxisDirection % CalibrationLayout::AxisOrientationCount);
}

FVector2D FMapCalibration::OffsetInMetersAt(FVector2D UV) const {
	return (UV - MapCalibrationUtils::OriginPoints[OriginIndex]) * FVector2D(WidthMeters, HeightMeters);
}

FVector FMapCalibration::ConvertCoordinatesToUE(FVector Meters) const {
	const FVector2D ImageOffsetMeters = MapCalibrationUtils::AxisDirections[XAxisDirection] * Meters.X +
										MapCalibrationUtils::AxisDirections[YAxisDirection] * Meters.Y;
	return FVector(-ImageOffsetMeters.Y, ImageOffsetMeters.X, Meters.Z) * MapUnits::CentimetersPerMeter;
}

FVector FMapCalibration::ConvertCoordinatesToYAML(FVector Cm) const {
	const FVector2D ImageOffsetMeters(Cm.Y / MapUnits::CentimetersPerMeter, -Cm.X / MapUnits::CentimetersPerMeter);
	return FVector(FVector2D::DotProduct(ImageOffsetMeters, MapCalibrationUtils::AxisDirections[XAxisDirection]),
				   FVector2D::DotProduct(ImageOffsetMeters, MapCalibrationUtils::AxisDirections[YAxisDirection]),
				   Cm.Z / MapUnits::CentimetersPerMeter);
}

FVector UMapCalibrationSubsystem::MapMetersToUE(FVector Meters) const {
	return ActiveCalibration.IsReady() ? ActiveCalibration.ConvertCoordinatesToUE(Meters) : FVector::ZeroVector;
}

FVector UMapCalibrationSubsystem::UEToMapMeters(FVector Centimeters) const {
	return ActiveCalibration.IsReady() ? ActiveCalibration.ConvertCoordinatesToYAML(Centimeters) : FVector::ZeroVector;
}

int32 UMapCalibrationPreview::NativePaint(const FPaintArgs& Args,
										  const FGeometry& Geometry,
										  const FSlateRect& Clip,
										  FSlateWindowElementList& Out,
										  int32 Layer,
										  const FWidgetStyle& Style,
										  bool Enabled) const {
	const int32 BaseLayer = Super::NativePaint(Args, Geometry, Clip, Out, Layer, Style, Enabled);
	if (!Picture) return BaseLayer;
	const auto PreviewRect = MapCalibrationUtils::GetPreviewRect(Geometry, Picture.Get());
	if (PreviewRect.Size.X <= 0 || PreviewRect.Size.Y <= 0) return BaseLayer;

	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.SetResourceObject(Picture.Get());
	Brush.SetImageSize(FVector2f(PreviewRect.Size));
	FSlateDrawElement::MakeBox(
		Out,
		BaseLayer + PreviewLayer::Image,
		Geometry.ToPaintGeometry(FVector2f(PreviewRect.Size), FSlateLayoutTransform(FVector2f(PreviewRect.Start))),
		&Brush,
		ESlateDrawEffect::None,
		FLinearColor::White);

	// preview rect lines and axis choice
	auto Line = [&](FVector2D LineStart, FVector2D LineEnd, FLinearColor Color, float Thickness, int32 Layer) {
		const TArray<FVector2D> Points{LineStart, LineEnd};
		FSlateDrawElement::MakeLines(
			Out, BaseLayer + Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	};

	const FLinearColor Mint(0.06f, 0.9f, 0.42f, 1);
	const FLinearColor Guide(0.0f, 0.65f, 0.2f, 0.75f);
	for (int32 i = 0; i < CalibrationLayout::CornerCount; ++i)
		for (int32 j = i + 1; j < CalibrationLayout::CornerCount; ++j)
			Line(PreviewRect.Point(i),
				 PreviewRect.Point(j),
				 Guide,
				 CalibrationLayout::GuideThickness,
				 PreviewLayer::Guides);

	if (Draft.OriginIndex >= 0) {
		const FVector2D OrigPosition = PreviewRect.Point(Draft.OriginIndex);
		for (int32 i = 0; i < CalibrationLayout::DirectionCount; ++i) {
			const FVector2D AxisDir = MapCalibrationUtils::AxisDirections[i];
			const FVector2D Perpendicular(-AxisDir.Y, AxisDir.X);
			const bool X = Draft.XAxisDirection == i;
			const bool Y = Draft.YAxisDirection == i;
			const bool Locked =
				Draft.XAxisDirection >= 0 && Draft.XAxisDirection % CalibrationLayout::AxisOrientationCount ==
												 i % CalibrationLayout::AxisOrientationCount;
			if (Draft.YAxisDirection >= 0 && !X && !Y) continue;
			FLinearColor Color = Mint;

			if (X) {
				Color = FLinearColor::Red;
			} else if (Y) {
				Color = FLinearColor::Green;
			} else if (Locked) {
				Color = FLinearColor::Gray;
			}
			const FVector2D EndPoint = OrigPosition + AxisDir * CalibrationLayout::RayLength;
			Line(OrigPosition,
				 EndPoint,
				 FLinearColor::Black,
				 CalibrationLayout::RayOutlineThickness,
				 PreviewLayer::RayOutline);
			Line(OrigPosition, EndPoint, Color, CalibrationLayout::RayThickness, PreviewLayer::Rays);
			if (X || Y) {
				Line(EndPoint,
					 EndPoint - AxisDir * CalibrationLayout::ArrowHeadLength +
						 Perpendicular * CalibrationLayout::ArrowHeadHalfWidth,
					 Color,
					 CalibrationLayout::RayThickness,
					 PreviewLayer::Rays);
				Line(EndPoint,
					 EndPoint - AxisDir * CalibrationLayout::ArrowHeadLength -
						 Perpendicular * CalibrationLayout::ArrowHeadHalfWidth,
					 Color,
					 CalibrationLayout::RayThickness,
					 PreviewLayer::Rays);
			}
		}
	}

	for (int32 i = 0; i < CalibrationLayout::OriginCount; ++i) {
		const FVector2D CircleCenter = PreviewRect.Point(i);
		for (int32 j = 0; j < CalibrationLayout::CircleSegmentCount; ++j) {
			const double StartPoint = CalibrationLayout::FullCircleRadians * j / CalibrationLayout::CircleSegmentCount;
			const double EndPoint =
				CalibrationLayout::FullCircleRadians * (j + 1) / CalibrationLayout::CircleSegmentCount;
			const FVector2D StartDir(FMath::Cos(StartPoint), FMath::Sin(StartPoint));
			const FVector2D EndDir(FMath::Cos(EndPoint), FMath::Sin(EndPoint));
			Line(CircleCenter + StartDir * CalibrationLayout::OriginRadius,
				 CircleCenter + EndDir * CalibrationLayout::OriginRadius,
				 FLinearColor::Black,
				 CalibrationLayout::OriginOutlineThickness,
				 PreviewLayer::OriginOutline);
			Line(CircleCenter + StartDir * CalibrationLayout::OriginRadius,
				 CircleCenter + EndDir * CalibrationLayout::OriginRadius,
				 Mint,
				 CalibrationLayout::OriginStrokeThickness,
				 PreviewLayer::OriginRing);
			if (Draft.OriginIndex == i)
				Line(CircleCenter,
					 CircleCenter + StartDir * CalibrationLayout::OriginFillRadius,
					 Mint,
					 CalibrationLayout::OriginStrokeThickness,
					 PreviewLayer::OriginFill);
		}
	}
	return BaseLayer + PreviewLayer::OriginFill;
}

FReply UMapCalibrationPreview::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) {
	if (!Picture || Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	const auto PreviewRect = MapCalibrationUtils::GetPreviewRect(Geometry, Picture.Get());
	const FVector2D MousePos(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()));
	for (int32 i = 0; i < CalibrationLayout::OriginCount; ++i) {
		if ((MousePos - PreviewRect.Point(i)).Size() <= CalibrationLayout::OriginHitRadius) {
			Draft.OriginIndex = i;
			Draft.XAxisDirection = Draft.YAxisDirection = INDEX_NONE; // reset both axes
			Changed.ExecuteIfBound();
			return FReply::Handled();
		}
	}

	// check for axes direction
	if (Draft.OriginIndex < 0 || Draft.YAxisDirection >= 0) return FReply::Handled();
	const FVector2D MouseOffset = MousePos - PreviewRect.Point(Draft.OriginIndex);
	for (int32 i = 0; i < CalibrationLayout::DirectionCount; ++i) {
		const FVector2D AxisDir = MapCalibrationUtils::AxisDirections[i];
		const double Along = FVector2D::DotProduct(MouseOffset, AxisDir);
		if (Along < CalibrationLayout::RayHitStart || Along > CalibrationLayout::RayHitEnd ||
			(MouseOffset - AxisDir * Along).Size() > CalibrationLayout::RayHitHalfWidth)
			continue;
		if (Draft.XAxisDirection < 0)
			Draft.XAxisDirection = i;
		else if (Draft.XAxisDirection % CalibrationLayout::AxisOrientationCount !=
				 i % CalibrationLayout::AxisOrientationCount)
			Draft.YAxisDirection = i;
		Changed.ExecuteIfBound();
		break;
	}
	return FReply::Handled();
}

namespace MapCalibrationUtils {
FString Root() {
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SemanticWorlds")));
}

bool IsValidWorldName(const FString& WorldName) {
	if (WorldName.Len() < WorldStorage::MinNameLength || WorldName.Len() > WorldStorage::MaxNameLength) return false;
	for (const TCHAR Character : WorldName) {
		if ((Character >= 'A' && Character <= 'Z') || (Character >= 'a' && Character <= 'z') ||
			(Character >= '0' && Character <= '9') || Character == '-' || Character == '_')
			continue;
		return false;
	}
	return true;
}

FString Folder(const FString& Name) { return FPaths::Combine(Root(), FString(WorldStorage::FolderPrefix) + Name); }

double ParseDimension(FString DimensionText) {
	DimensionText = DimensionText.TrimStartAndEnd().Replace(TEXT(","), TEXT("."));
	if (!DimensionText.IsNumeric()) return 0;
	const double Value = FCString::Atod(*DimensionText);
	return IsValidDimension(Value) ? Value : 0;
}

UTexture2D* DecodePng(const TArray<uint8>& Bytes) {
	constexpr auto& PngSignature = MapPng::Signature;
	if (Bytes.Num() < MapPng::DimensionHeaderSize ||
		FMemory::Memcmp(Bytes.GetData(), PngSignature, sizeof(PngSignature)) != 0)
		return nullptr;
	auto Dim = [&](int32 ByteOffset) -> uint32 {
		return (uint32(Bytes[ByteOffset]) << MapPng::HighByteShift) |
			   (uint32(Bytes[ByteOffset + 1]) << MapPng::SecondByteShift) |
			   (uint32(Bytes[ByteOffset + 2]) << MapPng::BitsPerByte) | uint32(Bytes[ByteOffset + 3]);
	};
	if (Dim(MapPng::WidthOffset) == 0 || Dim(MapPng::HeightOffset) == 0 ||
		Dim(MapPng::WidthOffset) > MapPng::MaxSidePixels || Dim(MapPng::HeightOffset) > MapPng::MaxSidePixels)
		return nullptr;
	return FImageUtils::ImportBufferAsTexture2D(Bytes);
}

bool CreateWorldFolder(const FString& Destination, const TArray<uint8>& PNG, const FString& WorldYAML) {
	IFileManager& FileManager = IFileManager::Get();
	if (PNG.IsEmpty() || FileManager.DirectoryExists(*Destination) || FileManager.FileExists(*Destination))
		return false;

	const FString StagingFolder = Root() / (TEXT("pending_") + FGuid::NewGuid().ToString());

	if (!FileManager.MakeDirectory(*StagingFolder, true)) return false;
	bool bPublished = false;

	ON_SCOPE_EXIT {
		if (!bPublished && !FileManager.DeleteDirectory(*StagingFolder, false, true))
			UE_LOG(LogTemp, Warning, TEXT("Failed to remove temporary world folder: %s"), *StagingFolder);
	};
	constexpr auto Encoding = FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM;
	if (!FFileHelper::SaveArrayToFile(PNG, *(StagingFolder / TEXT("map.png")))) return false;
	if (!FFileHelper::SaveStringToFile(TEXT("entities: []\n"), *(StagingFolder / TEXT("entities.yaml")), Encoding))
		return false;
	if (!FFileHelper::SaveStringToFile(WorldYAML, *(StagingFolder / TEXT("world.yaml")), Encoding)) return false;

	bPublished = FPlatformFileManager::Get().GetPlatformFile().MoveFile(*Destination, *StagingFolder);
	return bPublished;
}

bool Save(const FString& WorldName, const FMapCalibration& Calibration, const TArray<uint8>& PNG, bool bEditingWorld) {
	if (!IsValidWorldName(WorldName) || !Calibration.IsReady()) return false;
	IFileManager& FileManager = IFileManager::Get();
	const FString Dir = Folder(WorldName);
	const FString File = Dir / TEXT("world.yaml");
	const FString Temp = Dir / TEXT("world.pending");
	const FString EntitiesFilePath = Dir / TEXT("entities.yaml");
	const FString WorldYAML = FString::Printf(TEXT("version: %d\nname: '%s'\nimage: map.png\nwidth_m: %.*g\n")
												  TEXT("height_m: %.*g\norigin: %d\nx_dir: %d\ny_dir: %d\n"),
											  WorldStorage::FormatVersion,
											  *WorldName,
											  WorldStorage::DimensionPrecision,
											  Calibration.WidthMeters,
											  WorldStorage::DimensionPrecision,
											  Calibration.HeightMeters,
											  Calibration.OriginIndex,
											  Calibration.XAxisDirection,
											  Calibration.YAxisDirection);
	if (!bEditingWorld) return CreateWorldFolder(Dir, PNG, WorldYAML);
	{
		FString EntityText;
		if (!FileManager.FileExists(*File) || !FileManager.FileExists(*(Dir / TEXT("map.png"))) ||
			!FFileHelper::LoadFileToString(EntityText, *EntitiesFilePath) ||
			EntityText.TrimStartAndEnd() != TEXT("entities: []"))
			return false;
	}
	if (!FFileHelper::SaveStringToFile(WorldYAML, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		return false;
	return FileManager.Move(*File, *Temp, bEditingWorld);
}
} // namespace MapCalibrationUtils

bool UWorldEditorMenu::LoadWorldMap(const FString& RequestedWorldName, FMapCalibration& Data, UTexture2D*& Image) {
	if (!MapCalibrationUtils::IsValidWorldName(RequestedWorldName)) return false;
	const FString Dir = MapCalibrationUtils::Folder(RequestedWorldName);
	FString Text;
	TArray<uint8> Bytes;

	if (!FFileHelper::LoadFileToString(Text, *(Dir / TEXT("world.yaml"))) ||
		!FFileHelper::LoadFileToArray(Bytes, *(Dir / TEXT("map.png"))))
		return false;
	try {
		const YAML::Node WorldNodeYAML = YAML::Load(TCHAR_TO_UTF8(*Text));
		if (WorldNodeYAML["version"].as<int>() != WorldStorage::FormatVersion) return false;
		Data.WidthMeters = WorldNodeYAML["width_m"].as<double>();
		Data.HeightMeters = WorldNodeYAML["height_m"].as<double>();
		Data.OriginIndex = WorldNodeYAML["origin"].as<int>();
		Data.XAxisDirection = WorldNodeYAML["x_dir"].as<int>();
		Data.YAxisDirection = WorldNodeYAML["y_dir"].as<int>();
	} catch (const YAML::Exception& ParseError) {
		UE_LOG(LogTemp, Warning, TEXT("MapCalibration YAML: %s"), UTF8_TO_TCHAR(ParseError.what()));
		return false;
	}

	if (!Data.IsReady()) return false;
	Image = MapCalibrationUtils::DecodePng(Bytes);
	return Image != nullptr;
}

void UWorldEditorMenu::NativeOnInitialized() {
	Super::NativeOnInitialized();
	MapPreview->Changed.BindUObject(this, &UWorldEditorMenu::RefreshCalibrationForm);
	WidthInput->OnTextChanged.AddDynamic(this, &UWorldEditorMenu::OnDimensionChanged);
	HeightInput->OnTextChanged.AddDynamic(this, &UWorldEditorMenu::OnDimensionChanged);
	OpenWorldMenu();
}

void UWorldEditorMenu::SetMenuMode(int32 MenuMode) {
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
	const FString Pattern = MapCalibrationUtils::Root() / (FString(WorldStorage::FolderPrefix) + TEXT("*"));
	IFileManager::Get().FindFiles(WorldDirs, *Pattern, false, true);
	WorldDirs.Sort();

	for (const FString& Dir : WorldDirs) {
		const FString Key = Dir.Mid(WorldStorage::PrefixLength);
		if (MapCalibrationUtils::IsValidWorldName(Key) &&
			FPaths::FileExists(MapCalibrationUtils::Folder(Key) / TEXT("world.yaml")))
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
	if (!MapCalibrationUtils::IsValidWorldName(Key)) {
		SetStatusMessage(FString::Printf(TEXT(" Enter the World name: %d-%d Sybols A-Z, a-z, 0-9, _ or -."),
										 WorldStorage::MinNameLength,
										 WorldStorage::MaxNameLength));
		return;
	}
	if (IFileManager::Get().DirectoryExists(*MapCalibrationUtils::Folder(Key))) {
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
	UTexture2D* SelectedMapTexture = MapCalibrationUtils::DecodePng(PngBytes);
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
	if (!LoadWorldMap(Key, LoadedCalibration, SelectedMapTexture)) {
		SetStatusMessage(TEXT("Check the choice of world.yaml and map.png."));
		return;
	}
	ActivateWorldMap(Key, LoadedCalibration, SelectedMapTexture, false);
}

void UWorldEditorMenu::EditMapCalibration() {
	const FString Key = MapComboBox->GetSelectedOption();
	FMapCalibration LoadedCalibration;
	UTexture2D* SelectedMapTexture = nullptr;
	if (!LoadWorldMap(Key, LoadedCalibration, SelectedMapTexture)) {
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
	if (bWrite && !MapCalibrationUtils::Save(Name, MapSettings, PngBytes, bEditingExistingWorld)) {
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