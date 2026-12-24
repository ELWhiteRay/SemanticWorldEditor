#pragma once
#include "CoreMinimal.h"
#include "Scene/PlacementTypes.h"
THIRD_PARTY_INCLUDES_START
#include <yaml-cpp/yaml.h>
THIRD_PARTY_INCLUDES_END
namespace PlacementFiles {
struct FPiece {
	FString MeshName;
	FVector Center;
	FVector Size;
	FRotator Rotation;
};

TArray<FPiece> ObjectPieces(const YAML::Node& Geometry);
void DestroySet(TMap<FGuid, TWeakObjectPtr<AActor>>& Set);
FString Detail(const FString& Path, const char* Key, const FString& Code, TArray<FString>& Issues);
}
