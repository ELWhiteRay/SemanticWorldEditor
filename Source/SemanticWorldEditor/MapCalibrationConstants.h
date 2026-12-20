#pragma once

#include "CoreMinimal.h"

namespace MapUnits {
inline constexpr double CentimetersPerMeter = 100.0;
inline constexpr double MaxDimensionMeters = 10000.0;
inline constexpr int32 MinFractionalDigits = 1;
}

namespace CalibrationLayout {
inline constexpr int32 CornerCount = 4;
inline constexpr int32 OriginCount = CornerCount + 1;
inline constexpr int32 DirectionCount = 4;
inline constexpr int32 AxisOrientationCount = 2;
inline constexpr double CenterFraction = 0.5;
inline constexpr double PaddingPerSide = 52.0;
inline constexpr double TotalPadding = 2.0 * PaddingPerSide;
inline constexpr double RayLength = 40.0;
inline constexpr double ArrowHeadLength = 10.0;
inline constexpr double ArrowHeadHalfWidth = 6.0;
inline constexpr int32 CircleSegmentCount = 24;
inline constexpr double FullCircleRadians = 2.0 * UE_DOUBLE_PI;
inline constexpr double OriginRadius = 7.0;
inline constexpr double OriginFillRadius = 6.0;
inline constexpr double OriginHitRadius = 10.0;
inline constexpr double RayHitStart = 11.0;
inline constexpr double RayHitEnd = 50.0;
inline constexpr double RayHitHalfWidth = 11.0;
inline constexpr float GuideThickness = 1.5f;
inline constexpr float RayOutlineThickness = 6.0f;
inline constexpr float RayThickness = 3.0f;
inline constexpr float OriginOutlineThickness = 5.0f;
inline constexpr float OriginStrokeThickness = 2.0f;
}

namespace PreviewLayer {
inline constexpr int32 Image = 1;
inline constexpr int32 Guides = 2;
inline constexpr int32 RayOutline = 3;
inline constexpr int32 Rays = 4;
inline constexpr int32 OriginOutline = 5;
inline constexpr int32 OriginRing = 6;
inline constexpr int32 OriginFill = 7;
}

namespace MapPng {
inline constexpr uint8 Signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
inline constexpr int32 WidthOffset = 16;
inline constexpr int32 HeightOffset = WidthOffset + sizeof(uint32);
inline constexpr int32 DimensionHeaderSize = HeightOffset + sizeof(uint32);
inline constexpr int32 BitsPerByte = 8;
inline constexpr int32 HighByteShift = 3 * BitsPerByte;
inline constexpr int32 SecondByteShift = 2 * BitsPerByte;
inline constexpr int32 MaxSidePixels = 4096;
}

namespace WorldStorage {
inline constexpr int32 MinNameLength = 1;
inline constexpr int32 MaxNameLength = 48;
inline constexpr int32 DimensionPrecision = 12;
inline constexpr int32 FormatVersion = 1;
inline constexpr TCHAR FolderPrefix[] = TEXT("W_");
inline constexpr int32 PrefixLength = UE_ARRAY_COUNT(FolderPrefix) - 1;
}

namespace WorldMenuMode {
inline constexpr int32 WorldList = 0;
inline constexpr int32 Calibration = 1;
inline constexpr int32 Scene = 2;
}

namespace MapView {
inline constexpr int32 SurfaceMaterialSlot = 0;
inline constexpr int32 RequiredActorCount = 1;
inline constexpr double SurfaceOffsetCm = 1.0;
inline constexpr double FramedCentimetersPerMeter = 110.0; // 100 cm + 10% framing margin
inline constexpr double MinimumCameraHeightCm = 1000.0;
inline constexpr double TopDownPitchDegrees = -90.0;
}

namespace CalibrationDebug {
inline constexpr double HeightCm = 4.0;
inline constexpr float OriginRadiusCm = 7.0f;
inline constexpr int32 SphereSegments = 12;
inline constexpr float DurationSeconds = 8.0f;
inline constexpr float ArrowSize = 18.0f;
inline constexpr float ArrowThickness = 2.0f;
inline constexpr uint8 DepthPriority = 0;
inline constexpr double AxisLengthMeters = 1.0;
inline constexpr double SampleXMeters = 5.0;
inline constexpr double SampleYMeters = 3.0;
inline constexpr double SampleZMeters = 0.75;
}
