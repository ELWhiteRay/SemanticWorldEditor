#pragma once

#include "CoreMinimal.h"
#include "Calibration/MapCalibration.h"

class UTexture2D;

namespace WorldStorage {
inline constexpr int32 MinNameLength = 1;
inline constexpr int32 MaxNameLength = 48;
inline constexpr int32 DimensionPrecision = 12;
inline constexpr int32 FormatVersion = 1;
inline constexpr TCHAR FolderPrefix[] = TEXT("W_");
inline constexpr int32 PrefixLength = UE_ARRAY_COUNT(FolderPrefix) - 1;

FString Root();
bool IsValidWorldName(const FString& WorldName);
FString Folder(const FString& Name);
UTexture2D* DecodePng(const TArray<uint8>& Bytes);
bool Save(const FString& WorldName, const FMapCalibration& Calibration, const TArray<uint8>& PNG, bool bEditingWorld);
bool LoadWorldMap(const FString& RequestedWorldName, FMapCalibration& Data, UTexture2D*& Image);
bool Recover(const FString& Directory);
bool Restore(const FString& Folder);
bool SavePair(const FString& Folder, const FString& Entities, const FString& World);
}
