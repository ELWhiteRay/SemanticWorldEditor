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

void ASemanticWorldScene::OpenWorld()
{
	const FString WorldPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/ECWM/worlds/example.yaml"));
	FString WorldText;

	const bool bLoaded = FFileHelper::LoadFileToString(WorldText, *WorldPath);
	if (!bLoaded) {
		UE_LOG(LogTemp, Error, TEXT("couldn't be read: %s"), *WorldPath);
		return;
	}
	
	try {
		const YAML::Node World = YAML::Load(TCHAR_TO_UTF8(*WorldText));
		const YAML::Node Entities = World["entities"];

		if (!Entities.IsSequence()) {
			UE_LOG(LogTemp, Error, TEXT("Expected a list in 'entities'"));
			return;
		}

		for (const YAML::Node& Entity : Entities) {
			if (Entity["name"].as<std::string>("") == "sim_table") {
				const std::string ModelType = Entity["type"].as<std::string>();
				const double PositionX = Entity["pose"]["x"].as<double>();

				UE_LOG(LogTemp, Display, TEXT("Found sim_table: type=%s, x=%.2f m"),
					UTF8_TO_TCHAR(ModelType.c_str()), PositionX);
				return;
			}
		}

		UE_LOG(LogTemp, Warning, TEXT("sim_table was not found"));
	
	}
	catch (const YAML::Exception& Error) {
		UE_LOG(LogTemp, Error, TEXT("YAML error: %s"), UTF8_TO_TCHAR(Error.what()));
	}

}