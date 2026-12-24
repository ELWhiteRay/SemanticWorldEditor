#pragma once

#include "CoreMinimal.h"
#include "Calibration/MapCalibration.h"
#include "PlacementTypes.generated.h"

USTRUCT(BlueprintType)
struct FPlacementItem {
	GENERATED_BODY()
	//object properties
	UPROPERTY(BlueprintReadOnly)
	FGuid Id;
	UPROPERTY(BlueprintReadOnly)
	FString ObjectName;
	UPROPERTY(BlueprintReadOnly)
	FString ModelTypePath;
	UPROPERTY(BlueprintReadOnly)
	FString ModelLibraryGroup;
	UPROPERTY(BlueprintReadOnly)
	FString Label;

	//postion
	UPROPERTY(BlueprintReadOnly)
	FVector PositionMeters = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly)
	double YawDegrees = 0;
	UPROPERTY(BlueprintReadOnly)
	FVector Scale = FVector::OneVector;
	UPROPERTY(BlueprintReadOnly)
	FVector PhysicalDimensionMeters = FVector::ZeroVector;

	//warnings
	UPROPERTY(BlueprintReadOnly)
	bool bMissingCoordinates = false;
	UPROPERTY(BlueprintReadOnly)
	bool bMissingModel = false;
	UPROPERTY(BlueprintReadOnly)
	TArray<FString> Warnings;

	//obejct card data
	UPROPERTY(BlueprintReadOnly)
	FString Geometry;
	UPROPERTY(BlueprintReadOnly)
	FString Interaction;
	UPROPERTY(BlueprintReadOnly)
	FString Observation;
	UPROPERTY(BlueprintReadOnly)
	FString Properties;

	FString OriginalObject;
	TArray<FString> Ignored;
	bool bMirrored = false;
};

struct FPlacementSnapshot {
	FMapCalibration MapCalibration;
	TArray<FPlacementItem> InWorldObjects;
	FString WorldSettings;
};
