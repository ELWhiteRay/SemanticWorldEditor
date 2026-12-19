// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SemanticWorldScene.generated.h"

UCLASS()
class SEMANTICWORLDEDITOR_API ASemanticWorldScene : public AActor {
	GENERATED_BODY()

  public:
	// Sets default values for this actor's properties
	ASemanticWorldScene();
	UFUNCTION(BlueprintCallable, Category = "ECWM")
	void OpenWorld();

	// Called every frame
	virtual void Tick(float DeltaTime) override;

  private:
	UPROPERTY()
	TObjectPtr<AActor> Table;

  protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
};
