#include "MapCalibrationSubsystem.h"

FVector UMapCalibrationSubsystem::MapMetersToUE(FVector Meters) const {
	return ActiveCalibration.IsReady() ? ActiveCalibration.ConvertCoordinatesToUE(Meters) : FVector::ZeroVector;
}

FVector UMapCalibrationSubsystem::UEToMapMeters(FVector Centimeters) const {
	return ActiveCalibration.IsReady() ? ActiveCalibration.ConvertCoordinatesToYAML(Centimeters) : FVector::ZeroVector;
}
