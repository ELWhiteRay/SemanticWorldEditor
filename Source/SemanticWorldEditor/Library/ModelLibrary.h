#pragma once
#include "CoreMinimal.h"
#include "Scene/PlacementTypes.h"
THIRD_PARTY_INCLUDES_START
#include <yaml-cpp/yaml.h>
THIRD_PARTY_INCLUDES_END
namespace PlacementFiles {
bool IsValidModelTypePath(const FString& ModelTypePath);
bool CopyModelFolder(const FString& SourceFolder, const FString& DestinationFolder);
bool ChooseFolder(FString& SelectedFolder);
}
