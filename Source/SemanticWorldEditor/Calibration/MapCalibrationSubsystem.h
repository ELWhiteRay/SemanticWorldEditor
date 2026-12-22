#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MapCalibration.h"
#include "MapCalibrationSubsystem.generated.h"

// current map options of the existing world
// form sybsystem to be able to get the data also if the widget is destroyed; as long as the UWordl exists
UCLASS()
class SEMANTICWORLDEDITOR_API UMapCalibrationSubsystem : public UWorldSubsystem {
	GENERATED_BODY()

  public:
	FMapCalibration ActiveCalibration;
	FString ActiveWorldName;

	UFUNCTION(BlueprintPure, Category = "Map Calibration")
	bool HasActiveCalibration() const { return ActiveCalibration.IsReady(); }

	UFUNCTION(BlueprintPure, Category = "Map Calibration")
	FVector MapMetersToUE(FVector Meters) const;
	UFUNCTION(BlueprintPure, Category = "Map Calibration")
	FVector UEToMapMeters(FVector Centimeters) const;
};
