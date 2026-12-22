#pragma once

#include "CoreMinimal.h"
#include "MapCalibrationConstants.h"

// map parameters and math calibrations
struct FMapCalibration {
	double WidthMeters = 0;
	double HeightMeters = 0;
	int32 OriginIndex = INDEX_NONE;
	int32 YAxisDirection = INDEX_NONE;
	int32 XAxisDirection = INDEX_NONE;

	bool IsReady() const;
	FVector2D OffsetInMetersAt(FVector2D UVImagePosition) const;
	FVector ConvertCoordinatesToUE(FVector Meters) const;
	FVector ConvertCoordinatesToYAML(FVector Cm) const;
};

namespace MapCalibrationUtils {
extern const FVector2D OriginPoints[CalibrationLayout::OriginCount];
extern const FVector2D AxisDirections[CalibrationLayout::DirectionCount];

bool IsValidDimension(double DimesionMeters);
double ParseDimension(FString DimensionText);
}
