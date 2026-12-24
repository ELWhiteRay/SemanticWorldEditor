#include "ModelLibrary.h"
#include "Scene/PlacementEditor.h"
#include "Storage/PlacementYaml.h"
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
bool IsValidModelTypePath(const FString& ModelTypePath) {
	if (ModelTypePath.IsEmpty() || ModelTypePath.StartsWith(TEXT("/")) || ModelTypePath.EndsWith(TEXT("/")))
		return false;

	TArray<FString> PathParts;
	ModelTypePath.ParseIntoArray(PathParts, TEXT("/"), false);

	for (const FString& PathPart : PathParts) {
		if (PathPart.IsEmpty() || PathPart.EndsWith(TEXT(" "))) return false;

		for (const TCHAR Character : PathPart) {
			if (FChar::IsAlnum(Character) || Character == '_' || Character == '-' || Character == ' ') continue;

			return false;
		}
	}

	return true;
}

bool CopyModelFolder(const FString& SourceFolder, const FString& DestinationFolder) {
	IFileManager& FileManager = IFileManager::Get();
	const FString SourcePath = FPaths::ConvertRelativePathToFull(SourceFolder);
	const FString DestinationPath = FPaths::ConvertRelativePathToFull(DestinationFolder);

	if (FileManager.DirectoryExists(*DestinationPath) || FPaths::IsUnderDirectory(DestinationPath, SourcePath))
		return false;

	const FString DestinationParent = FPaths::GetPath(DestinationPath);

	if (!FileManager.MakeDirectory(*DestinationParent, true)) return false;

	const FString TemporaryFolder = DestinationParent / (TEXT(".copy_") + FGuid::NewGuid().ToString());

	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	YAML::Node YamlGeometryData;

	const bool bCopied = PlatformFile.CopyDirectoryTree(*TemporaryFolder, *SourcePath, false);

	// check yaml existance and primitives
	if (bCopied && LoadYaml(TemporaryFolder / TEXT("simple_geometry.yaml"), YamlGeometryData) &&
		FindYamlField(YamlGeometryData, TEXT("primitives")).IsSequence() &&
		PlatformFile.MoveFile(*DestinationPath, *TemporaryFolder))
		return true;

	FileManager.DeleteDirectory(*TemporaryFolder, false, true);
	return false;
}

bool ChooseFolder(FString& SelectedFolder) {
#if WITH_EDITOR
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();

	if (!DesktopPlatform) return false;

	const bool bFolderSelected =
		DesktopPlatform->OpenDirectoryDialog(nullptr, TEXT("Select folder"), FPaths::ProjectDir(), SelectedFolder);

	if (!bFolderSelected) return false;

	FPaths::NormalizeDirectoryName(SelectedFolder);
	return true;
#else
	return false;
#endif
}

}
bool APlacementEditor::Scan() {
	ModelTypes.Reset();
	ModelGroups.Reset();

	if (LibraryPath.IsEmpty() || !FPaths::DirectoryExists(LibraryPath)) return false;
	TArray<FString> Folders;
	IFileManager::Get().FindFilesRecursive(Folders, *LibraryPath, TEXT("*"), false, true);
	for (const FString& Path : Folders) {
		FString Relative = Path;
		if (!FPaths::MakePathRelativeTo(Relative, *(LibraryPath + TEXT("/")))) continue;
		FPaths::NormalizeDirectoryName(Relative);
		if (!PlacementFiles::IsValidModelTypePath(Relative)) continue;
		if (FPaths::FileExists(Path / TEXT("simple_geometry.yaml"))) {
			ModelTypes.AddUnique(Relative);
			ModelGroups.AddUnique(FPaths::GetPath(Relative));
		} else {
			ModelGroups.AddUnique(Relative);
		}
	}
	ModelTypes.Sort();
	ModelGroups.Sort();
	return true;
}

bool APlacementEditor::ConnectLibrary() {
	FString Path;

	if (!PlacementFiles::ChooseFolder(Path)) return Fail(TEXT("No library selected"));
	LibraryPath = FPaths::ConvertRelativePathToFull(Path);
	GConfig->SetString(TEXT("SemanticWorld"), TEXT("Library"), *LibraryPath, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	return RefreshLibrary();
}

bool APlacementEditor::RefreshLibrary() {
	if (!Scan()) return Fail(TEXT("Library not found"));
	if (bReady) return Publish(ItemsInTheWorld, true, false, WorldCalibration, Settings);
	Changed.Broadcast();
	return true;
}

bool APlacementEditor::NewGroup(const FString& GroupName) {
	if (LibraryPath.IsEmpty() || !PlacementFiles::IsValidModelTypePath(GroupName) || GroupName.Contains(TEXT("/")))
		return Fail(TEXT("Invalid group or library"));
	const FString Target = LibraryPath / GroupName;
	if (FPaths::DirectoryExists(Target) || !IFileManager::Get().MakeDirectory(*Target, true))
		return Fail(TEXT("Cannot create a group"));
	return RefreshLibrary();
}

bool APlacementEditor::NewElement(const FString& GroupName) {
	FString Source;
	if (!ModelGroups.Contains(GroupName) || !PlacementFiles::ChooseFolder(Source))
		return Fail(TEXT("Select a model folder"));
	const FString ModelType = FPaths::Combine(GroupName, FPaths::GetCleanFilename(Source));
	if (!PlacementFiles::IsValidModelTypePath(ModelType)) return Fail(TEXT("Invalid type"));
	const FString Target = LibraryPath / ModelType;
	if (!FPaths::IsSamePath(Source, Target) && !PlacementFiles::CopyModelFolder(Source, Target))
		return Fail(TEXT("Cannot copy model: check geometry and destination"));
	return RefreshLibrary();
}

FString APlacementEditor::Resolve(const FString& ModelType, bool bCopy) const {
	if (!PlacementFiles::IsValidModelTypePath(ModelType)) return FString();

	const FString Local = WorldDirectory / TEXT("models") / ModelType;
	if (FPaths::FileExists(Local / TEXT("simple_geometry.yaml"))) return Local;

	if (!ModelTypes.Contains(ModelType)) return FString();

	const FString Source = LibraryPath / ModelType;
	if (!bCopy) return Source;

	if (PlacementFiles::CopyModelFolder(Source, Local)) return Local;

	return FString();
}
