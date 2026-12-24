#include "WorldStorage.h"
#include "Calibration/MapCalibrationConstants.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

THIRD_PARTY_INCLUDES_START
#include <yaml-cpp/yaml.h>
THIRD_PARTY_INCLUDES_END

namespace WorldStorage {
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

constexpr auto Encoding = FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM; // Yaml utf8 without BOM

bool WriteChecked(const FString& Path, const FString& Value) {
	FString Check;
	return FFileHelper::SaveStringToFile(Value, *Path, Encoding) && FFileHelper::LoadFileToString(Check, *Path) &&
		   Check == Value;
}

bool Restore(const FString& Folder) {
	IFileManager& Files = IFileManager::Get();
	const FString Marker = Folder / TEXT("rollback.flag");

	if (!Files.FileExists(*Marker)) return true;

	for (const TCHAR* Filename : {TEXT("entities.yaml"), TEXT("world.yaml")}) {
		const FString Path = Folder / Filename;
		FString Original;

		if (!FFileHelper::LoadFileToString(Original, *(Path + TEXT(".backup"))) || !WriteChecked(Path, Original))
			return false;
	}
	return Files.Delete(*Marker, true);
}

bool SavePair(const FString& Folder, const FString& Entities, const FString& World) {
	IFileManager& Files = IFileManager::Get();

	if (!Restore(Folder)) return false;
	const FString Marker = Folder / TEXT("rollback.flag");
	const FString Layout = Folder / TEXT("entities.yaml");
	const FString Map = Folder / TEXT("world.yaml");

	for (const FString& Path : {Layout, Map}) {
		FString Previous;
		if (!FFileHelper::LoadFileToString(Previous, *Path) || !WriteChecked(Path + TEXT(".backup"), Previous))
			return false;
		const FString& Content = Path == Layout ? Entities : World;
		if (!WriteChecked(Path + TEXT(".pending"), Content)) return false;
	}
	if (!WriteChecked(Marker, TEXT("rollback"))) return false;
	if (Files.Move(*Layout, *(Layout + TEXT(".pending")), true) && Files.Move(*Map, *(Map + TEXT(".pending")), true) &&
		Files.Delete(*Marker, true))
		return true;
	Restore(Folder);
	return false;
}

bool Recover(const FString& Folder) { return WorldStorage::Restore(Folder); }

bool LoadWorldMap(const FString& RequestedWorldName, FMapCalibration& Data, UTexture2D*& Image) {
	if (!IsValidWorldName(RequestedWorldName)) return false;
	const FString Dir = Folder(RequestedWorldName);
	if (!WorldStorage::Recover(Dir)) return false;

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
	Image = DecodePng(Bytes);
	return Image != nullptr;
}
}
