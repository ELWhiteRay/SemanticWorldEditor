#include "MapCalibrationPreview.h"
#include "Calibration/MapCalibrationConstants.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"

namespace MapCalibrationUtils {
struct FMapPreviewRect {
	FVector2D Start, Size;
	FVector2D Point(int32 Index) const { return Start + Size * OriginPoints[Index]; }
};

FMapPreviewRect GetPreviewRect(const FGeometry& Geometry, const UTexture2D* Texture) {
	const FVector2D Area(Geometry.GetLocalSize());
	const FVector2D Pixels(Texture->GetSizeX(), Texture->GetSizeY());
	const double FitScale = FMath::Max(0.0,
									   FMath::Min((Area.X - CalibrationLayout::TotalPadding) / Pixels.X,
												  (Area.Y - CalibrationLayout::TotalPadding) / Pixels.Y));
	const FVector2D Size = Pixels * FitScale;
	return {(Area - Size) * CalibrationLayout::CenterFraction, Size};
}
}

int32 UMapCalibrationPreview::NativePaint(const FPaintArgs& Args,
										  const FGeometry& Geometry,
										  const FSlateRect& Clip,
										  FSlateWindowElementList& Out,
										  int32 Layer,
										  const FWidgetStyle& Style,
										  bool Enabled) const {
	const int32 BaseLayer = Super::NativePaint(Args, Geometry, Clip, Out, Layer, Style, Enabled);
	if (!Picture) return BaseLayer;
	const auto PreviewRect = MapCalibrationUtils::GetPreviewRect(Geometry, Picture.Get());
	if (PreviewRect.Size.X <= 0 || PreviewRect.Size.Y <= 0) return BaseLayer;

	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.SetResourceObject(Picture.Get());
	Brush.SetImageSize(FVector2f(PreviewRect.Size));
	FSlateDrawElement::MakeBox(
		Out,
		BaseLayer + PreviewLayer::Image,
		Geometry.ToPaintGeometry(FVector2f(PreviewRect.Size), FSlateLayoutTransform(FVector2f(PreviewRect.Start))),
		&Brush,
		ESlateDrawEffect::None,
		FLinearColor::White);

	// preview rect lines and axis choice
	auto Line = [&](FVector2D LineStart, FVector2D LineEnd, FLinearColor Color, float Thickness, int32 Layer) {
		const TArray<FVector2D> Points{LineStart, LineEnd};
		FSlateDrawElement::MakeLines(
			Out, BaseLayer + Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	};

	const FLinearColor Mint(0.06f, 0.9f, 0.42f, 1);
	const FLinearColor Guide(0.0f, 0.65f, 0.2f, 0.75f);
	for (int32 i = 0; i < CalibrationLayout::CornerCount; ++i)
		for (int32 j = i + 1; j < CalibrationLayout::CornerCount; ++j)
			Line(PreviewRect.Point(i),
				 PreviewRect.Point(j),
				 Guide,
				 CalibrationLayout::GuideThickness,
				 PreviewLayer::Guides);

	if (Draft.OriginIndex >= 0) {
		const FVector2D OrigPosition = PreviewRect.Point(Draft.OriginIndex);
		for (int32 i = 0; i < CalibrationLayout::DirectionCount; ++i) {
			const FVector2D AxisDir = MapCalibrationUtils::AxisDirections[i];
			const FVector2D Perpendicular(-AxisDir.Y, AxisDir.X);
			const bool X = Draft.XAxisDirection == i;
			const bool Y = Draft.YAxisDirection == i;
			const bool Locked =
				Draft.XAxisDirection >= 0 && Draft.XAxisDirection % CalibrationLayout::AxisOrientationCount ==
												 i % CalibrationLayout::AxisOrientationCount;
			if (Draft.YAxisDirection >= 0 && !X && !Y) continue;
			FLinearColor Color = Mint;

			if (X) {
				Color = FLinearColor::Red;
			} else if (Y) {
				Color = FLinearColor::Green;
			} else if (Locked) {
				Color = FLinearColor::Gray;
			}
			const FVector2D EndPoint = OrigPosition + AxisDir * CalibrationLayout::RayLength;
			Line(OrigPosition,
				 EndPoint,
				 FLinearColor::Black,
				 CalibrationLayout::RayOutlineThickness,
				 PreviewLayer::RayOutline);
			Line(OrigPosition, EndPoint, Color, CalibrationLayout::RayThickness, PreviewLayer::Rays);
			if (X || Y) {
				Line(EndPoint,
					 EndPoint - AxisDir * CalibrationLayout::ArrowHeadLength +
						 Perpendicular * CalibrationLayout::ArrowHeadHalfWidth,
					 Color,
					 CalibrationLayout::RayThickness,
					 PreviewLayer::Rays);
				Line(EndPoint,
					 EndPoint - AxisDir * CalibrationLayout::ArrowHeadLength -
						 Perpendicular * CalibrationLayout::ArrowHeadHalfWidth,
					 Color,
					 CalibrationLayout::RayThickness,
					 PreviewLayer::Rays);
			}
		}
	}

	for (int32 i = 0; i < CalibrationLayout::OriginCount; ++i) {
		const FVector2D CircleCenter = PreviewRect.Point(i);
		for (int32 j = 0; j < CalibrationLayout::CircleSegmentCount; ++j) {
			const double StartPoint = CalibrationLayout::FullCircleRadians * j / CalibrationLayout::CircleSegmentCount;
			const double EndPoint =
				CalibrationLayout::FullCircleRadians * (j + 1) / CalibrationLayout::CircleSegmentCount;
			const FVector2D StartDir(FMath::Cos(StartPoint), FMath::Sin(StartPoint));
			const FVector2D EndDir(FMath::Cos(EndPoint), FMath::Sin(EndPoint));
			Line(CircleCenter + StartDir * CalibrationLayout::OriginRadius,
				 CircleCenter + EndDir * CalibrationLayout::OriginRadius,
				 FLinearColor::Black,
				 CalibrationLayout::OriginOutlineThickness,
				 PreviewLayer::OriginOutline);
			Line(CircleCenter + StartDir * CalibrationLayout::OriginRadius,
				 CircleCenter + EndDir * CalibrationLayout::OriginRadius,
				 Mint,
				 CalibrationLayout::OriginStrokeThickness,
				 PreviewLayer::OriginRing);
			if (Draft.OriginIndex == i)
				Line(CircleCenter,
					 CircleCenter + StartDir * CalibrationLayout::OriginFillRadius,
					 Mint,
					 CalibrationLayout::OriginStrokeThickness,
					 PreviewLayer::OriginFill);
		}
	}
	return BaseLayer + PreviewLayer::OriginFill;
}

FReply UMapCalibrationPreview::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) {
	if (!Picture || Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	const auto PreviewRect = MapCalibrationUtils::GetPreviewRect(Geometry, Picture.Get());
	const FVector2D MousePos(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()));
	for (int32 i = 0; i < CalibrationLayout::OriginCount; ++i) {
		if ((MousePos - PreviewRect.Point(i)).Size() <= CalibrationLayout::OriginHitRadius) {
			Draft.OriginIndex = i;
			Draft.XAxisDirection = Draft.YAxisDirection = INDEX_NONE; // reset both axes
			Changed.ExecuteIfBound();
			return FReply::Handled();
		}
	}

	// check for axes direction
	if (Draft.OriginIndex < 0 || Draft.YAxisDirection >= 0) return FReply::Handled();
	const FVector2D MouseOffset = MousePos - PreviewRect.Point(Draft.OriginIndex);
	for (int32 i = 0; i < CalibrationLayout::DirectionCount; ++i) {
		const FVector2D AxisDir = MapCalibrationUtils::AxisDirections[i];
		const double Along = FVector2D::DotProduct(MouseOffset, AxisDir);
		if (Along < CalibrationLayout::RayHitStart || Along > CalibrationLayout::RayHitEnd ||
			(MouseOffset - AxisDir * Along).Size() > CalibrationLayout::RayHitHalfWidth)
			continue;
		if (Draft.XAxisDirection < 0)
			Draft.XAxisDirection = i;
		else if (Draft.XAxisDirection % CalibrationLayout::AxisOrientationCount !=
				 i % CalibrationLayout::AxisOrientationCount)
			Draft.YAxisDirection = i;
		Changed.ExecuteIfBound();
		break;
	}
	return FReply::Handled();
}
