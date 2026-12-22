// Fill out your copyright notice in the Description page of Project Settings.

#include "SemanticWorldScene.h"
#include "Calibration/MapCalibrationConstants.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
THIRD_PARTY_INCLUDES_START
#include <yaml-cpp/yaml.h>
THIRD_PARTY_INCLUDES_END

// Sets default values
ASemanticWorldScene::ASemanticWorldScene() {
	// Set this actor to call Tick() every frame
	PrimaryActorTick.bCanEverTick = false;
}

// Called when the game starts or when spawned

// Called every frame

namespace {
bool LoadYamlFile(const FString& Path, YAML::Node& OutDocument) {
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path)) {
		UE_LOG(LogTemp, Error, TEXT("Could not read YAML: %s"), *Path);
		return false;
	}

	try {
		OutDocument = YAML::Load(TCHAR_TO_UTF8(*Text));
		return true;
	} catch (const YAML::Exception& Error) {
		UE_LOG(LogTemp, Error, TEXT("Invalid YAML in %s: %s"), *Path, UTF8_TO_TCHAR(Error.what()));
		return false;
	}
}

AActor* LoadModelGeometry(UWorld* World,
						  const FString& DataDirectory, // path to ECWM data
						  const FString& ModelType,		// e.g. example/simple_table
						  const FVector& Position,
						  const FRotator& Rotation) {

	if (!World) {
		UE_LOG(LogTemp, Error, TEXT("Cannot create model: World in not available"));
		return nullptr;
	}
	const FString ModelPath = FPaths::Combine(DataDirectory, TEXT("models"), ModelType, TEXT("simple_geometry.yaml"));

	YAML::Node Model;
	if (!LoadYamlFile(ModelPath, Model)) return nullptr;

	const YAML::Node Primitives = Model["primitives"];
	if (!Primitives.IsSequence()) {
		UE_LOG(LogTemp, Error, TEXT("Expected primitives in %s"), *ModelPath);
		return nullptr;
	}

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));

	if (!Cube) {
		UE_LOG(LogTemp, Error, TEXT("Could not load Unreal cube mesh"));
		return nullptr;
	}

	AActor* ActorObject = World->SpawnActor<AActor>(Position, Rotation);

	if (!ActorObject) return nullptr;

	USceneComponent* Root = NewObject<USceneComponent>(ActorObject);
	ActorObject->SetRootComponent(Root);
	Root->RegisterComponent();
	ActorObject->SetActorLocationAndRotation(Position, Rotation);

	int32 PartsCount = 0;

	try {
		for (const YAML::Node& Primitive : Primitives) {
			const YAML::Node Box = Primitive["box"];
			if (!Box.IsMap()) continue;

			const YAML::Node Pose = Box["pose"];
			const YAML::Node Size = Box["size"];

			const FVector LocalPosition(Pose["x"].as<double>(0.0) * MapUnits::CentimetersPerMeter,
										Pose["y"].as<double>(0.0) * MapUnits::CentimetersPerMeter,
										Pose["z"].as<double>(0.0) * MapUnits::CentimetersPerMeter);

			const FVector BoxScale(Size["x"].as<double>(), Size["y"].as<double>(), Size["z"].as<double>());

			if (BoxScale.X <= 0 || BoxScale.Y <= 0 || BoxScale.Z <= 0) {
				UE_LOG(LogTemp, Error, TEXT("Invalid box size in %s"), *ModelPath);
				ActorObject->Destroy();
				return nullptr;
			}

			UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(ActorObject);

			Component->SetStaticMesh(Cube);
			Component->SetupAttachment(Root);
			Component->SetRelativeLocation(LocalPosition);
			Component->SetRelativeScale3D(BoxScale);
			Component->RegisterComponent();

			PartsCount++;
		}
	} catch (const YAML::Exception& Error) {
		UE_LOG(LogTemp, Error, TEXT("Invalid geometry in %s: %s"), *ModelPath, UTF8_TO_TCHAR(Error.what()));
		ActorObject->Destroy();
		return nullptr;
	}

	if (PartsCount == 0) {
		UE_LOG(LogTemp, Error, TEXT("No supported boxes in %s"), *ModelPath);
		ActorObject->Destroy();
		return nullptr;
	}

	UE_LOG(LogTemp, Display, TEXT("Created model with %d boxes"), PartsCount);
	return ActorObject;
}

AActor* LoadExampleWorld(UWorld* UnrealWorld, const FString& DataDirectory) {
	const FString WorldPath = FPaths::Combine(DataDirectory, TEXT("worlds"), TEXT("example.yaml"));

	YAML::Node World;
	if (!LoadYamlFile(WorldPath, World)) {
		return nullptr;
	}

	const YAML::Node Entities = World["entities"];
	if (!Entities.IsSequence()) {
		UE_LOG(LogTemp, Error, TEXT("Expected a list in 'entities': %s"), *WorldPath);
		return nullptr;
	}

	for (const YAML::Node& Entity : Entities) {
		if (Entity["name"].as<std::string>("") != "sim_table") {
			continue;
		}

		const std::string TypeText = Entity["type"].as<std::string>();
		const FString ModelType = UTF8_TO_TCHAR(TypeText.c_str());
		const double PositionX = Entity["pose"]["x"].as<double>();

		UE_LOG(LogTemp, Display, TEXT("Found sim_table: type=%s, x=%.2f m"), *ModelType, PositionX);

		const double PositionY = Entity["pose"]["y"].as<double>(0.0);
		const double Yaw = Entity["pose"]["zw"].as<double>(0.0);

		return LoadModelGeometry(UnrealWorld,
								 DataDirectory,
								 ModelType,
								 FVector(PositionX * MapUnits::CentimetersPerMeter, PositionY * MapUnits::CentimetersPerMeter, 0.0),
								 FRotator(0.0, FMath::RadiansToDegrees(Yaw), 0.0));
	}

	UE_LOG(LogTemp, Warning, TEXT("sim_table was not found"));
	return nullptr;
}
} // namespace

void ASemanticWorldScene::OpenWorld() {
	const FString DataDirectory = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/ECWM"));

	try {
		AActor* NewTable = LoadExampleWorld(GetWorld(), DataDirectory);
		if (NewTable) {
			if (IsValid(Table)) {
				Table->Destroy();
			}
			Table = NewTable;
		}
	} catch (const YAML::Exception& Error) {
		UE_LOG(LogTemp, Error, TEXT("Could not read YAML fields: %s"), UTF8_TO_TCHAR(Error.what()));
	}
}
