#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/WorldSubsystem.h"
#include "MapCalibration.generated.h"

class UButton;
class UComboBoxString;
class UEditableTextBox;
class UTextBlock;
class UTexture2D;
class UMaterialInstanceDynamic; 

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

// controlls the menu, buttons, saves and downloads
UCLASS()
class SEMANTICWORLDEDITOR_API UWorldEditorMenu : public UUserWidget {
	GENERATED_BODY()

  public:
	UFUNCTION(BlueprintCallable, Category = "Map Calibration")
	void ChooseMapImage();
	UFUNCTION(BlueprintCallable, Category = "Map Calibration")
	void OpenSavedWorld();
	UFUNCTION(BlueprintCallable, Category = "Map Calibration")
	void EditMapCalibration();
	UFUNCTION(BlueprintCallable, Category = "Map Calibration")
	void ApplyMapCalibration();
	UFUNCTION(BlueprintCallable, Category = "Map Calibration")
	void CancelMapCalibration();
	UFUNCTION(BlueprintCallable, Category = "Map Calibration")
	void OpenWorldMenu();
	UPROPERTY(EditDefaultsOnly, Category = "Map Calibration")
	bool bShowCalibrationGuides = false;

  protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> MainPanel;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> SetupPanel;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UComboBoxString> MapComboBox;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> WorldNameInput;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> WidthInput;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> HeightInput;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HintText;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ApplyButton;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMapCalibrationPreview> MapPreview;

  private:
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> ActivatedMapTexture;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MapMaterialInst;

	FString WorldName;
	TArray<uint8> PngBytes;
	bool bEditingExistingWorld = false;

	UFUNCTION()
	void OnDimensionChanged(const FText& Value);
	void RefreshCalibrationForm();
	void SetMenuMode(int32 Mode);
	void SetStatusMessage(const FString& Status);
	void ShowCalibrationForm();
	bool LoadWorldMap(const FString& RequestedWorldName, FMapCalibration& Data, UTexture2D*& Image);
	bool ActivateWorldMap(const FString& Name, const FMapCalibration& MapCalibration, UTexture2D* Image, bool bWrite);
};