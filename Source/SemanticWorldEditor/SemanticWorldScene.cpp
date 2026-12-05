// Fill out your copyright notice in the Description page of Project Settings.


#include "SemanticWorldScene.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
THIRD_PARTY_INCLUDES_START
#include <yaml-cpp/yaml.h>
THIRD_PARTY_INCLUDES_END

// Sets default values
ASemanticWorldScene::ASemanticWorldScene()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

}

// Called when the game starts or when spawned
void ASemanticWorldScene::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void ASemanticWorldScene::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}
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
        }
        catch (const YAML::Exception& Error) {
            UE_LOG(LogTemp, Error, TEXT("Invalid YAML in %s: %s"),
                *Path, UTF8_TO_TCHAR(Error.what()));
            return false;
        }
    }

    void LoadModelGeometry(const FString& DataDirectory, const FString& ModelType) {
        const FString ModelPath = FPaths::Combine(
            DataDirectory, TEXT("models"), ModelType, TEXT("simple_geometry.yaml"));

        YAML::Node Model;
        if (!LoadYamlFile(ModelPath, Model)) {
            return;
        }

        const YAML::Node Primitives = Model["primitives"];
        if (!Primitives.IsSequence()) {
            UE_LOG(LogTemp, Error, TEXT("Expected a list in 'primitives': %s"), *ModelPath);
            return;
        }

        int32 BoxCount = 0;
        for (const YAML::Node& Primitive : Primitives) {
            if (Primitive["box"].IsMap()) {
                ++BoxCount;
            }
        }

        UE_LOG(LogTemp, Display, TEXT("Model geometry loaded: %d boxes"), BoxCount);
    }

    void LoadExampleWorld(const FString& DataDirectory) {
        const FString WorldPath = FPaths::Combine(
            DataDirectory, TEXT("worlds"), TEXT("example.yaml"));

        YAML::Node World;
        if (!LoadYamlFile(WorldPath, World)) {
            return;
        }

        const YAML::Node Entities = World["entities"];
        if (!Entities.IsSequence()) {
            UE_LOG(LogTemp, Error, TEXT("Expected a list in 'entities': %s"), *WorldPath);
            return;
        }

        for (const YAML::Node& Entity : Entities) {
            if (Entity["name"].as<std::string>("") != "sim_table") {
                continue;
            }

            const std::string TypeText = Entity["type"].as<std::string>();
            const FString ModelType = UTF8_TO_TCHAR(TypeText.c_str());
            const double PositionX = Entity["pose"]["x"].as<double>();

            UE_LOG(LogTemp, Display, TEXT("Found sim_table: type=%s, x=%.2f m"),
                *ModelType, PositionX);

            LoadModelGeometry(DataDirectory, ModelType);
            return;
        }

        UE_LOG(LogTemp, Warning, TEXT("sim_table was not found."));
    }
}

void ASemanticWorldScene::OpenWorld() {
    const FString DataDirectory = FPaths::Combine(
        FPaths::ProjectDir(), TEXT("Data/ECWM"));

    try {
        LoadExampleWorld(DataDirectory);
    }
    catch (const YAML::Exception& Error) {
        UE_LOG(LogTemp, Error, TEXT("Could not read YAML fields: %s"),
            UTF8_TO_TCHAR(Error.what()));
    }
}