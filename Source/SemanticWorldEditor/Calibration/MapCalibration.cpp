#include "MapCalibration.h"

namespace MapCalibrationUtils {
// 0 top left, 1 top right, 2 bottom left, 3 bottom right, 4 center
const FVector2D OriginPoints[CalibrationLayout::OriginCount] =
	{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {CalibrationLayout::CenterFraction, CalibrationLayout::CenterFraction}};
// 0 right, 1 down, 2 left, 3 up
const FVector2D AxisDirections[CalibrationLayout::DirectionCount] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

bool IsValidDimension(double DimesionMeters) {
	return FMath::IsFinite(DimesionMeters) && DimesionMeters > 0.0 && DimesionMeters <= MapUnits::MaxDimensionMeters;
}
} // namespace MapCalibrationUtils

bool FMapCalibration::IsReady() const {
	return MapCalibrationUtils::IsValidDimension(WidthMeters) && MapCalibrationUtils::IsValidDimension(HeightMeters) &&
		   OriginIndex >= 0 && OriginIndex < CalibrationLayout::OriginCount && XAxisDirection >= 0 &&
		   XAxisDirection < CalibrationLayout::DirectionCount && YAxisDirection >= 0 &&
		   YAxisDirection < CalibrationLayout::DirectionCount &&
		   (XAxisDirection % CalibrationLayout::AxisOrientationCount !=
			YAxisDirection % CalibrationLayout::AxisOrientationCount);
}

FVector2D FMapCalibration::OffsetInMetersAt(FVector2D UV) const {
	return (UV - MapCalibrationUtils::OriginPoints[OriginIndex]) * FVector2D(WidthMeters, HeightMeters);
}

FVector FMapCalibration::ConvertCoordinatesToUE(FVector Meters) const {
	const FVector2D ImageOffsetMeters = MapCalibrationUtils::AxisDirections[XAxisDirection] * Meters.X +
										MapCalibrationUtils::AxisDirections[YAxisDirection] * Meters.Y;
	return FVector(-ImageOffsetMeters.Y, ImageOffsetMeters.X, Meters.Z) * MapUnits::CentimetersPerMeter;
}

FVector FMapCalibration::ConvertCoordinatesToYAML(FVector Cm) const {
	const FVector2D ImageOffsetMeters(Cm.Y / MapUnits::CentimetersPerMeter, -Cm.X / MapUnits::CentimetersPerMeter);
	return FVector(FVector2D::DotProduct(ImageOffsetMeters, MapCalibrationUtils::AxisDirections[XAxisDirection]),
				   FVector2D::DotProduct(ImageOffsetMeters, MapCalibrationUtils::AxisDirections[YAxisDirection]),
				   Cm.Z / MapUnits::CentimetersPerMeter);
}

namespace MapCalibrationUtils {
double ParseDimension(FString DimensionText) {
	DimensionText = DimensionText.TrimStartAndEnd().Replace(TEXT(","), TEXT("."));
	if (!DimensionText.IsNumeric()) return 0;
	const double Value = FCString::Atod(*DimensionText);
	return IsValidDimension(Value) ? Value : 0;
}
} // namespace MapCalibrationUtils
