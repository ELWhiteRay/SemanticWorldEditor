#pragma once
#include "CoreMinimal.h"
#include "Scene/PlacementTypes.h"
THIRD_PARTY_INCLUDES_START
#include <yaml-cpp/yaml.h>
THIRD_PARTY_INCLUDES_END
namespace PlacementFiles {
FString YamlValueToText(const YAML::Node& Node, const FString& Default = FString());
FString YamlNodeToText(const YAML::Node& Node);
bool LoadYaml(const FString& Path, YAML::Node& Output);
YAML::Node FindYamlField(const YAML::Node& ParentNode, const TCHAR* FieldName);
void WriteYamlVector(YAML::Node Node, const FVector& Vector);
FVector ReadYamlVector(const YAML::Node& Node, double DefaultComponentPosition = 0.0);
FQuat ReadYamlOrientation(const YAML::Node& Node);
bool IsValidPlacementTransformation(const FPlacementItem& Item);
FPlacementItem ReadYamlPlacementItem(const YAML::Node& Node, bool bLocalWorld);
FString PlacementItemsToYaml(const TArray<FPlacementItem>& Items);
}
