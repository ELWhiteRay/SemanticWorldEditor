#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Calibration/MapCalibration.h"
#include "WorldEditorMenu.generated.h"

class UButton;
class UComboBoxString;
class UEditableTextBox;
class UTextBlock;
class UTexture2D;
class UMaterialInstanceDynamic;
class UMapCalibrationPreview;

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

	UFUNCTION(BlueprintImplementableEvent)
	void EditorVisibilityChanged(bool bInScene);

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
	bool ActivateWorldMap(const FString& Name, const FMapCalibration& MapCalibration, UTexture2D* Image, bool bWrite);
};
