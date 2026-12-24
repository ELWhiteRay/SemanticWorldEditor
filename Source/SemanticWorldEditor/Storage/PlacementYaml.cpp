#include "PlacementYaml.h"
#include "Scene/PlacementEditor.h"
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
FString YamlValueToText(const YAML::Node& Node, const FString& Default) {
	if (!Node || !Node.IsScalar()) return Default;

	return UTF8_TO_TCHAR(Node.Scalar().c_str());
}

FString YamlNodeToText(const YAML::Node& Node) {
	const std::string Data = YAML::Dump(Node);

	return UTF8_TO_TCHAR(Data.c_str());
}

bool LoadYaml(const FString& Path, YAML::Node& Output) {
	FString Source;

	if (!FFileHelper::LoadFileToString(Source, *Path)) return false;

	try {
		Output = YAML::Load(TCHAR_TO_UTF8(*Source));
		return Output.IsMap();
	} catch (const YAML::Exception&) {
		return false;
	}
}

YAML::Node FindYamlField(const YAML::Node& ParentNode, const TCHAR* FieldName) {
	if (!ParentNode || !ParentNode.IsMap()) return YAML::Node(YAML::NodeType::Undefined);

	const FString RequestedName = FString(FieldName).ToLower();

	for (const auto& Field : ParentNode) {
		if (!Field.first.IsScalar()) continue;

		const FString ExistingName = UTF8_TO_TCHAR(Field.first.Scalar().c_str());
		if (ExistingName.ToLower() == RequestedName) return Field.second;
	}

	return YAML::Node(YAML::NodeType::Undefined);
}

void WriteYamlVector(YAML::Node Node, const FVector& Vector) {
	Node["x"] = Vector.X;
	Node["y"] = Vector.Y;
	Node["z"] = Vector.Z;
}

FVector ReadYamlVector(const YAML::Node& Node, double DefaultComponentPosition) {
	if (!Node || !Node.IsMap()) return FVector(DefaultComponentPosition);

	return FVector(FindYamlField(Node, TEXT("x")).as<double>(DefaultComponentPosition),
				   FindYamlField(Node, TEXT("y")).as<double>(DefaultComponentPosition),
				   FindYamlField(Node, TEXT("z")).as<double>(DefaultComponentPosition));
}

FQuat ReadYamlOrientation(const YAML::Node& Node) {
	if (!Node || !Node.IsMap()) return FQuat::Identity;

	const FVector VectorPart = ReadYamlVector(Node);

	FQuat Orientation(VectorPart.X, VectorPart.Y, VectorPart.Z, Node["w"].as<double>(1.0));

	if (Orientation.ContainsNaN() || Orientation.SizeSquared() <= UE_SMALL_NUMBER) return FQuat::Identity;

	Orientation.Normalize();
	return Orientation;
}

bool IsValidPlacementTransformation(const FPlacementItem& Item) {
	if (Item.PositionMeters.ContainsNaN() || Item.Scale.ContainsNaN()) return false;
	if (!FMath::IsFinite(Item.YawDegrees) || (Item.Scale.GetMin() <= 0.0)) return false;

	return true;
}

FPlacementItem ReadYamlPlacementItem(const YAML::Node& Node, bool bLocalWorld) {
	FPlacementItem Item;

	Item.OriginalObject = YamlNodeToText(Node);
	Item.Id = FGuid::NewGuid();

	if (bLocalWorld && Node["id"]) FGuid::Parse(YamlValueToText(Node["id"]), Item.Id);

	Item.ObjectName = YamlValueToText(Node["name"], TEXT("Object"));
	if (Item.ObjectName.IsEmpty()) Item.ObjectName = TEXT("Object");

	Item.ModelTypePath = YamlValueToText(Node["type"]);
	Item.ModelLibraryGroup = FPaths::GetPath(Item.ModelTypePath);
	Item.Label = YamlValueToText(Node["label"], Item.ObjectName);

	const bool bUsesPose = Node["pose"] && Node["pose"].IsMap();
	const YAML::Node PositionNode = bUsesPose ? Node["pose"] : Node["position"];

	Item.bMissingCoordinates = !PositionNode || !PositionNode.IsMap() || !PositionNode["x"] || !PositionNode["y"];

	if (!Item.bMissingCoordinates) {
		Item.PositionMeters =
			FVector(PositionNode["x"].as<double>(), PositionNode["y"].as<double>(), PositionNode["z"].as<double>(0.0));
	}

	if (bUsesPose) {
		const double YawRadians = PositionNode["zw"].as<double>(0.0);
		Item.YawDegrees = FMath::RadiansToDegrees(YawRadians);
	} else {
		const FQuat Orientation = ReadYamlOrientation(Node["orientation"]);
		Item.YawDegrees = Orientation.Rotator().Yaw;
	}

	Item.Scale = ReadYamlVector(Node["scale"], 1.0);

	if (bLocalWorld) {
		Item.bMissingCoordinates |= Node["missing_position"].as<bool>(false);
		Item.bMirrored = Node["mirrored"].as<bool>(false);

		const YAML::Node IgnoredWarnings = Node["ignored"];

		if (IgnoredWarnings && IgnoredWarnings.IsSequence()) {
			for (const YAML::Node& WarningNode : IgnoredWarnings) {
				Item.Ignored.Add(YamlValueToText(WarningNode));
			}
		}
	}

	return Item;
}

FString PlacementItemsToYaml(const TArray<FPlacementItem>& Items) {
	YAML::Node Node;
	Node["entities"] = YAML::Node(YAML::NodeType::Sequence);
	for (const auto& Item : Items) {
		YAML::Node Entity(YAML::NodeType::Map);

		if (!Item.OriginalObject.IsEmpty()) Entity = YAML::Load(TCHAR_TO_UTF8(*Item.OriginalObject));

		Entity["id"] = TCHAR_TO_UTF8(*Item.Id.ToString());
		Entity["name"] = TCHAR_TO_UTF8(*Item.ObjectName);
		Entity["type"] = TCHAR_TO_UTF8(*Item.ModelTypePath);
		Entity["group"] = TCHAR_TO_UTF8(*Item.ModelLibraryGroup);
		Entity["label"] = TCHAR_TO_UTF8(*Item.Label);
		Entity["mirrored"] = Item.bMirrored;
		Entity["missing_position"] = Item.bMissingCoordinates;
		Entity["ignored"] = YAML::Node(YAML::NodeType::Sequence);

		for (const FString& Code : Item.Ignored)
			Entity["ignored"].push_back(TCHAR_TO_UTF8(*Code));
		Entity["scale"] = YAML::Node(YAML::NodeType::Map);
		WriteYamlVector(Entity["scale"], Item.Scale);

		if (!Entity["pose"].IsMap() && Entity["position"].IsMap()) {
			Entity.remove("pose");
			WriteYamlVector(Entity["position"], Item.PositionMeters);
			FQuat Rotation = ReadYamlOrientation(Entity["orientation"]);
			const double Delta = FMath::DegreesToRadians(Item.YawDegrees - Rotation.Rotator().Yaw);
			Rotation = FQuat(FVector::UpVector, Delta) * Rotation;
			Entity["orientation"] = YAML::Node(YAML::NodeType::Map);
			WriteYamlVector(Entity["orientation"], FVector(Rotation.X, Rotation.Y, Rotation.Z));
			Entity["orientation"]["w"] = Rotation.W;
		} else {
			Entity.remove("position");
			Entity.remove("orientation");
			if (!Entity["pose"].IsMap()) Entity["pose"] = YAML::Node(YAML::NodeType::Map);
			WriteYamlVector(Entity["pose"], Item.PositionMeters);
			Entity["pose"]["zw"] = FMath::DegreesToRadians(Item.YawDegrees);
		}
		Node["entities"].push_back(Entity);
	}
	return YamlNodeToText(Node);
}

}
