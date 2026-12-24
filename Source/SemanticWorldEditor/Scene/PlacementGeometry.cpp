#include "PlacementGeometry.h"
#include "Scene/PlacementEditor.h"
#include "Storage/PlacementYaml.h"
#include "Library/ModelLibrary.h"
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
constexpr double DiameterKoefficient = 2.0;
constexpr double MarkerSizeMeters = 0.4;
constexpr double CaptionHeight = 0.5;
TArray<FPiece> ObjectPieces(const YAML::Node& Geometry) {
	TArray<FPiece> Result;
	const YAML::Node Primitives = FindYamlField(Geometry, TEXT("primitives"));

	if (!Primitives || !Primitives.IsSequence()) return Result;

	for (const YAML::Node& Entry : Primitives) {
		if (!Entry.IsMap()) continue;
		for (const FString& Shape : {FString("box"), FString("sphere"), FString("cylinder"), FString("capsule")}) {
			const YAML::Node Part = FindYamlField(Entry, *Shape);

			if (!Part || !Part.IsMap()) continue;
			const YAML::Node Pose = FindYamlField(Part, TEXT("pose"));
			const YAML::Node Size = FindYamlField(Part, TEXT("size"));

			if (!Size || !Size.IsMap()) continue;

			const FVector Center = ReadYamlVector(Pose);
			double Yaw = 0;

			if (Pose && Pose.IsMap()) Yaw = FMath::RadiansToDegrees(FindYamlField(Pose, TEXT("zw")).as<double>(0.0));
			const FRotator Rotation(0, Yaw, 0);

			if (Center.ContainsNaN() || !FMath::IsFinite(Yaw)) continue;

			if (Shape == TEXT("box")) {
				const FVector Extent = ReadYamlVector(Size);

				if (!Extent.ContainsNaN() && Extent.GetMin() > 0)
					Result.Add(FPiece{TEXT("Cube"), Center, Extent, Rotation});
				continue;
			}

			const double Diameter = DiameterKoefficient * FindYamlField(Size, TEXT("r")).as<double>(0.0);
			const double Length = FindYamlField(Size, TEXT("l")).as<double>(0.0);

			if (!FMath::IsFinite(Diameter) || !FMath::IsFinite(Length) || Diameter <= 0 || Length < 0) continue;

			if (Shape == TEXT("sphere") || (Shape == TEXT("capsule") && Length == 0)) {
				Result.Add(FPiece{TEXT("Sphere"), Center, FVector(Diameter), Rotation});
				continue;
			}
			if (Length <= 0) continue;
			Result.Add(FPiece{TEXT("Cylinder"), Center, FVector(Diameter, Diameter, Length), Rotation});

			if (Shape == TEXT("capsule")) {
				const FVector Offset = FVector::UpVector * Length / DiameterKoefficient;
				Result.Add(FPiece{TEXT("Sphere"), Center + Offset, FVector(Diameter), Rotation});
				Result.Add(FPiece{TEXT("Sphere"), Center - Offset, FVector(Diameter), Rotation});
			}
		}
	}
	return Result;
}

void DestroySet(TMap<FGuid, TWeakObjectPtr<AActor>>& Set) {
	for (auto& Pair : Set) {
		if (Pair.Value.IsValid()) Pair.Value->Destroy();
	}
	Set.Reset();
}

FString Detail(const FString& Path, const char* Key, const FString& Code, TArray<FString>& Issues) {
	YAML::Node Data;

	if (LoadYaml(Path, Data) && Data[std::string(Key)].IsSequence()) return YamlNodeToText(Data);
	Issues.Add(Code);
	return FString();
}
}
FTransform APlacementEditor::TransformFor(const FPlacementItem& Item) const {
	const double Angle = FMath::DegreesToRadians(Item.YawDegrees);
	const double Cosine = FMath::Cos(Angle);
	const double Sine = FMath::Sin(Angle);
	const FVector Forward = WorldCalibration.ConvertCoordinatesToUE(FVector(Cosine, Sine, 0)).GetSafeNormal();
	const FVector Side = WorldCalibration.ConvertCoordinatesToUE(FVector(-Sine, Cosine, 0)).GetSafeNormal();
	FVector Visual = Item.Scale;
	const bool bReflected = FVector::CrossProduct(Forward, Side).Z < 0;
	if (bReflected != Item.bMirrored) Visual.Y *= -1;
	return FTransform(Forward.Rotation(), WorldCalibration.ConvertCoordinatesToUE(Item.PositionMeters), Visual);
}

AActor* APlacementEditor::SpawnItem(FPlacementItem& Item, bool bCopy) {
	using namespace PlacementFiles;
	const FString Model = Resolve(Item.ModelTypePath, bCopy);

	if (bCopy && Model.IsEmpty() && ModelTypes.Contains(Item.ModelTypePath)) return nullptr;
	TArray<FPiece> Parts;
	Item.Geometry.Reset();
	Item.Interaction.Reset();
	Item.Observation.Reset();
	Item.Properties = Item.OriginalObject;
	Item.Warnings.Reset();

	if (Item.bMissingCoordinates) Item.Warnings.Add(TEXT("MissingPosition"));
	if (!Model.IsEmpty()) {
		YAML::Node Geometry;
		if (LoadYaml(Model / TEXT("simple_geometry.yaml"), Geometry)) {
			try {
				Parts = ObjectPieces(Geometry);
				Item.Geometry = YamlNodeToText(Geometry);
			} catch (const YAML::Exception&) {
				Parts.Reset();
			}
		}
		Item.Interaction =
			Detail(Model / TEXT("affordances.yaml"), "storages", TEXT("MissingAffordances"), Item.Warnings);
		Item.Observation = Detail(Model / TEXT("spirits.yaml"), "spirits", TEXT("MissingSpirits"), Item.Warnings);
	}

	Item.bMissingModel = Parts.IsEmpty();
	if (Item.bMissingModel) {
		Item.Warnings.Add(TEXT("MissingModel"));
		Parts.Add(FPiece{TEXT("Cube"),
						 FVector::UpVector * MarkerSizeMeters / DiameterKoefficient,
						 FVector(MarkerSizeMeters),
						 FRotator::ZeroRotator});
	}

	Item.Ignored.RemoveAll([&Item](const FString& Code) { return !Item.Warnings.Contains(Code); });
	for (const FString& Code : Item.Ignored)
		Item.Warnings.Remove(Code);

	AActor* ModelActor = GetWorld()->SpawnActor<AActor>();
	if (!ModelActor) return nullptr;
	ModelActor->SetActorHiddenInGame(true);
	ModelActor->SetActorEnableCollision(false);
	auto* Root = NewObject<USceneComponent>(ModelActor);
	ModelActor->SetRootComponent(Root);
	Root->RegisterComponent();
	FBox Bounds(ForceInit);

	for (const FPiece& Piece : Parts) {
		const FString Path = TEXT("/Engine/BasicShapes/") + Piece.MeshName + TEXT(".") + Piece.MeshName;
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || Mesh->GetBoundingBox().GetSize().GetMin() <= 0) {
			ModelActor->Destroy();
			return nullptr;
		}
		auto* Component = NewObject<UStaticMeshComponent>(ModelActor);
		Component->SetupAttachment(Root);
		Component->SetStaticMesh(Mesh);
		Component->SetRelativeLocationAndRotation(Piece.Center * MapUnits::CentimetersPerMeter, Piece.Rotation);
		Component->SetRelativeScale3D(Piece.Size * MapUnits::CentimetersPerMeter / Mesh->GetBoundingBox().GetSize());
		Component->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Component->SetCollisionResponseToAllChannels(ECR_Ignore);
		Component->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

		if (Item.bMissingModel && MissingMaterial) Component->SetMaterial(0, MissingMaterial);
		Component->RegisterComponent();
		Bounds += Mesh->GetBoundingBox().TransformBy(Component->GetRelativeTransform());
	}
	Item.PhysicalDimensionMeters = Bounds.GetSize() * Item.Scale / MapUnits::CentimetersPerMeter;

	if (Item.bMissingModel) {
		Item.PhysicalDimensionMeters = FVector::ZeroVector;
		auto* Caption = NewObject<UTextRenderComponent>(ModelActor);
		Caption->SetupAttachment(Root);
		Caption->SetText(FText::FromString(Item.ObjectName));
		Caption->SetRelativeLocation(FVector::UpVector * CaptionHeight * MapUnits::CentimetersPerMeter);
		Caption->SetRelativeRotation(FRotator(90, 0, 0));
		Caption->SetHorizontalAlignment(EHTA_Center);
		Caption->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Caption->RegisterComponent();
	}
	ModelActor->SetActorTransform(TransformFor(Item));

	return ModelActor;
}
