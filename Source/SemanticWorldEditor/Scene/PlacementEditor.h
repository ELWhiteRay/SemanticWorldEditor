#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Scene/PlacementTypes.h"
#include "PlacementEditor.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FPlacementChanged);

UCLASS()
class SEMANTICWORLDEDITOR_API APlacementEditor : public AActor {
	GENERATED_BODY()

  public:
	UPROPERTY(BlueprintAssignable)
	FPlacementChanged Changed;
	UPROPERTY(BlueprintReadOnly)
	FString WarningStatus;
	UPROPERTY(BlueprintReadOnly)
	TArray<FString> ModelGroups;
	UPROPERTY(BlueprintReadOnly)
	TArray<FString> ModelTypes;
	UPROPERTY(BlueprintReadOnly)
	TArray<FPlacementItem> ItemsInTheWorld;
	UPROPERTY(BlueprintReadOnly)
	TArray<FPlacementItem> YamlLinesPreview;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UMaterialInterface> MissingMaterial;

	UFUNCTION(BlueprintCallable)
	bool OpenActiveWorldArrangement();
	UFUNCTION(BlueprintCallable)
	bool ConnectLibrary();
	UFUNCTION(BlueprintCallable)
	bool RefreshLibrary();
	UFUNCTION(BlueprintCallable)
	bool NewGroup(const FString& GroupName);
	UFUNCTION(BlueprintCallable)
	bool NewElement(const FString& GroupName);
	UFUNCTION(BlueprintCallable)
	bool ChooseLayout();
	UFUNCTION(BlueprintCallable)
	void CancelImportPreview();
	UFUNCTION(BlueprintCallable)
	bool ApplyImport(const TArray<FGuid>& Checked, bool bReplace);
	UFUNCTION(BlueprintCallable)
	bool AddModel(const FString& ModelType, FVector PositionMeters, FVector ModelScale);


  protected:
	virtual void BeginPlay() override;

  private:
	FString LibraryPath;
	FString WorldDirectory;
	FString Settings;
	FMapCalibration WorldCalibration;
	TMap<FGuid, TWeakObjectPtr<AActor>> Actors;
	TArray<FPlacementSnapshot> History;
	FGuid SelectedId;
	bool bReady = false;

	bool Fail(const FString& Message);
	bool Scan();
	bool Read(const FString& Path, bool bLocal, TArray<FPlacementItem>& Output);
	FString Resolve(const FString& ModelType, bool bCopy) const;
	AActor* SpawnItem(FPlacementItem& Item, bool bCopy);
	FTransform TransformFor(const FPlacementItem& Item) const;
	bool Publish(TArray<FPlacementItem> Next,
				 bool bSave,
				 bool bRemember,
				 const FMapCalibration& NextMap,
				 const FString& NextSettings);
};
