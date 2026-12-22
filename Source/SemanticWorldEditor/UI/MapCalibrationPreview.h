#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Calibration/MapCalibration.h"
#include "MapCalibrationPreview.generated.h"

class UTexture2D;

// draws the map-preview; parent of WBP_MapCalibrationPreview
UCLASS()
class SEMANTICWORLDEDITOR_API UMapCalibrationPreview : public UUserWidget {
	GENERATED_BODY()

  public:
	FMapCalibration Draft;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Picture;

	FSimpleDelegate Changed;

  protected:
	virtual int32 NativePaint(const FPaintArgs& Args, //can be called from parent's class interface
							  const FGeometry& Geometry,
							  const FSlateRect& ClipRect,
							  FSlateWindowElementList& OutElement,
							  int32 StartLayer,
							  const FWidgetStyle& WidgetStyle,
							  bool Enabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
};
