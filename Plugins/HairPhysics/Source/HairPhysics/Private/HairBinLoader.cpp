#include "HairBinLoader.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace HairBinLoaderInternal
{
	static uint32 ReadUInt32LE(const uint8* Ptr)
	{
		return static_cast<uint32>(Ptr[0])
			| (static_cast<uint32>(Ptr[1]) << 8)
			| (static_cast<uint32>(Ptr[2]) << 16)
			| (static_cast<uint32>(Ptr[3]) << 24);
	}

	static uint16 ReadUInt16LE(const uint8* Ptr)
	{
		return static_cast<uint16>(Ptr[0])
			| (static_cast<uint16>(Ptr[1]) << 8);
	}

	static float ReadFloatLE(const uint8* Ptr)
	{
		float Value = 0.0f;
		FMemory::Memcpy(&Value, Ptr, sizeof(float));
		return Value;
	}

	static bool ParseThreeJsVectorToUE5Cm(const TArray<TSharedPtr<FJsonValue>>& Arr, FVector& OutVec)
	{
		if (Arr.Num() != 3)
		{
			return false;
		}
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
		if (!Arr[0].IsValid() || !Arr[1].IsValid() || !Arr[2].IsValid()
			|| !Arr[0]->TryGetNumber(X) || !Arr[1]->TryGetNumber(Y) || !Arr[2]->TryGetNumber(Z))
		{
			return false;
		}
		OutVec = FHairBinLoader::ConvertThreeJsMetersToUE5Cm(X, Y, Z);
		return true;
	}

	static bool ParseColliderSet(const TSharedPtr<FJsonObject>& JsonObj, FHairColliderSet& OutSet, FString& OutError)
	{
		OutSet.Ellipsoids.Reset();
		OutSet.Capsules.Reset();
		if (!JsonObj.IsValid())
		{
			return false;
		}

		const TArray<TSharedPtr<FJsonValue>>* EllipsoidArr = nullptr;
		if (JsonObj->TryGetArrayField(TEXT("ellipsoids"), EllipsoidArr) && EllipsoidArr != nullptr)
		{
			for (int32 Index = 0; Index < EllipsoidArr->Num(); ++Index)
			{
				const TSharedPtr<FJsonObject> ItemObj = (*EllipsoidArr)[Index].IsValid() ? (*EllipsoidArr)[Index]->AsObject() : nullptr;
				if (!ItemObj.IsValid())
				{
					OutError = FString::Printf(TEXT("Invalid ellipsoid entry at index %d"), Index);
					return false;
				}

				const TArray<TSharedPtr<FJsonValue>>* CenterArr = nullptr;
				const TArray<TSharedPtr<FJsonValue>>* RadiiArr = nullptr;
				if (!ItemObj->TryGetArrayField(TEXT("center"), CenterArr) || !ItemObj->TryGetArrayField(TEXT("radii"), RadiiArr))
				{
					OutError = FString::Printf(TEXT("Ellipsoid %d missing center or radii array"), Index);
					return false;
				}

				FHairColliderEllipsoid Ellipsoid;
				FString NameStr;
				if (ItemObj->TryGetStringField(TEXT("name"), NameStr))
				{
					Ellipsoid.Name = FName(*NameStr);
				}

				if (!ParseThreeJsVectorToUE5Cm(*CenterArr, Ellipsoid.LocalCenter)
					|| !ParseThreeJsVectorToUE5Cm(*RadiiArr, Ellipsoid.RadiiCm))
				{
					OutError = FString::Printf(TEXT("Ellipsoid %d has malformed center/radii"), Index);
					return false;
				}

				Ellipsoid.RadiiCm.X = FMath::Max(Ellipsoid.RadiiCm.X, 0.01);
				Ellipsoid.RadiiCm.Y = FMath::Max(Ellipsoid.RadiiCm.Y, 0.01);
				Ellipsoid.RadiiCm.Z = FMath::Max(Ellipsoid.RadiiCm.Z, 0.01);
				OutSet.Ellipsoids.Add(Ellipsoid);
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* CapsuleArr = nullptr;
		if (JsonObj->TryGetArrayField(TEXT("capsules"), CapsuleArr) && CapsuleArr != nullptr)
		{
			for (int32 Index = 0; Index < CapsuleArr->Num(); ++Index)
			{
				const TSharedPtr<FJsonObject> ItemObj = (*CapsuleArr)[Index].IsValid() ? (*CapsuleArr)[Index]->AsObject() : nullptr;
				if (!ItemObj.IsValid())
				{
					OutError = FString::Printf(TEXT("Invalid capsule entry at index %d"), Index);
					return false;
				}

				const TArray<TSharedPtr<FJsonValue>>* PointAArr = nullptr;
				const TArray<TSharedPtr<FJsonValue>>* PointBArr = nullptr;
				double RadiusM = 0.0;
				if (!ItemObj->TryGetArrayField(TEXT("a"), PointAArr)
					|| !ItemObj->TryGetArrayField(TEXT("b"), PointBArr)
					|| !ItemObj->TryGetNumberField(TEXT("radius"), RadiusM))
				{
					OutError = FString::Printf(TEXT("Capsule %d missing a, b, or radius"), Index);
					return false;
				}

				FHairColliderCapsule Capsule;
				FString NameStr;
				if (ItemObj->TryGetStringField(TEXT("name"), NameStr))
				{
					Capsule.Name = FName(*NameStr);
				}

				if (!ParseThreeJsVectorToUE5Cm(*PointAArr, Capsule.PointA)
					|| !ParseThreeJsVectorToUE5Cm(*PointBArr, Capsule.PointB))
				{
					OutError = FString::Printf(TEXT("Capsule %d has malformed endpoints"), Index);
					return false;
				}

				Capsule.RadiusCm = FMath::Max(static_cast<float>(RadiusM * 100.0), 0.01f);
				OutSet.Capsules.Add(Capsule);
			}
		}

		return true;
	}

	static FString ResolveGroomDirectory(const FString& DirectoryPath)
	{
		if (FPaths::DirectoryExists(DirectoryPath))
		{
			return DirectoryPath;
		}
		if (FPaths::IsRelative(DirectoryPath))
		{
			const FString ProjectRel = FPaths::Combine(FPaths::ProjectDir(), DirectoryPath);
			if (FPaths::DirectoryExists(ProjectRel))
			{
				return ProjectRel;
			}
			const FString ContentRel = FPaths::Combine(FPaths::ProjectContentDir(), DirectoryPath);
			if (FPaths::DirectoryExists(ContentRel))
			{
				return ContentRel;
			}
		}
		return DirectoryPath;
	}
}

bool FHairBinLoader::LoadFromGroomDirectory(
	const FString& DirectoryPath,
	EHairBodyProfile BodyProfile,
	FHairBinParsedData& OutData,
	FString& OutError)
{
	OutData = FHairBinParsedData();
	OutError.Empty();

	const FString ResolvedDir = HairBinLoaderInternal::ResolveGroomDirectory(DirectoryPath);
	const FString ManifestPath = FPaths::Combine(ResolvedDir, TEXT("groom.manifest.json"));

	if (!FPaths::FileExists(ManifestPath))
	{
		OutError = FString::Printf(TEXT("Missing groom.manifest.json at '%s'"), *ManifestPath);
		return false;
	}

	FString ManifestJsonString;
	if (!FFileHelper::LoadFileToString(ManifestJsonString, *ManifestPath))
	{
		OutError = FString::Printf(TEXT("Failed to read groom.manifest.json at '%s'"), *ManifestPath);
		return false;
	}

	TSharedPtr<FJsonObject> ManifestObj;
	const TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ManifestJsonString);
	if (!FJsonSerializer::Deserialize(JsonReader, ManifestObj) || !ManifestObj.IsValid())
	{
		OutError = FString::Printf(TEXT("Failed to parse JSON in '%s'"), *ManifestPath);
		return false;
	}

	FString FormatStr;
	if (ManifestObj->TryGetStringField(TEXT("format"), FormatStr) && FormatStr != TEXT("hairbin-v1"))
	{
		OutError = FString::Printf(TEXT("Unsupported groom format '%s' (expected 'hairbin-v1')"), *FormatStr);
		return false;
	}

	ManifestObj->TryGetStringField(TEXT("name"), OutData.GroomName);
	ManifestObj->TryGetStringField(TEXT("curvesObject"), OutData.CurvesObject);

	double PartXMeters = 0.0;
	if (ManifestObj->TryGetNumberField(TEXT("partX"), PartXMeters))
	{
		OutData.PartXCm = static_cast<float>(PartXMeters * 100.0);
	}

	// Parse colliders (female & male from collidersByBody, falling back to top-level colliders)
	FHairColliderSet DefaultColliders;
	const TSharedPtr<FJsonObject>* DefaultCollidersObj = nullptr;
	if (ManifestObj->TryGetObjectField(TEXT("colliders"), DefaultCollidersObj) && DefaultCollidersObj != nullptr)
	{
		if (!HairBinLoaderInternal::ParseColliderSet(*DefaultCollidersObj, DefaultColliders, OutError))
		{
			return false;
		}
	}

	OutData.FemaleColliders = DefaultColliders;
	OutData.MaleColliders = DefaultColliders;

	const TSharedPtr<FJsonObject>* CollidersByBodyObj = nullptr;
	if (ManifestObj->TryGetObjectField(TEXT("collidersByBody"), CollidersByBodyObj) && CollidersByBodyObj != nullptr)
	{
		const TSharedPtr<FJsonObject>* FemaleObj = nullptr;
		if ((*CollidersByBodyObj)->TryGetObjectField(TEXT("female"), FemaleObj) && FemaleObj != nullptr)
		{
			if (!HairBinLoaderInternal::ParseColliderSet(*FemaleObj, OutData.FemaleColliders, OutError))
			{
				return false;
			}
		}

		const TSharedPtr<FJsonObject>* MaleObj = nullptr;
		if ((*CollidersByBodyObj)->TryGetObjectField(TEXT("male"), MaleObj) && MaleObj != nullptr)
		{
			if (!HairBinLoaderInternal::ParseColliderSet(*MaleObj, OutData.MaleColliders, OutError))
			{
				return false;
			}
		}
	}

	OutData.ActiveColliders = (BodyProfile == EHairBodyProfile::Male)
		? OutData.MaleColliders
		: OutData.FemaleColliders;

	// Parse LOD tiers
	const TArray<TSharedPtr<FJsonValue>>* LodArray = nullptr;
	if (ManifestObj->TryGetArrayField(TEXT("lods"), LodArray) && LodArray != nullptr)
	{
		for (int32 Index = 0; Index < LodArray->Num(); ++Index)
		{
			const TSharedPtr<FJsonObject> LodObj = (*LodArray)[Index].IsValid() ? (*LodArray)[Index]->AsObject() : nullptr;
			if (!LodObj.IsValid())
			{
				continue;
			}
			FHairLODTier Tier;
			FString IdStr;
			if (LodObj->TryGetStringField(TEXT("id"), IdStr))
			{
				Tier.Id = FName(*IdStr);
			}
			LodObj->TryGetStringField(TEXT("label"), Tier.Label);

			double StrandRatio = 1.0;
			if (LodObj->TryGetNumberField(TEXT("strandRatio"), StrandRatio))
			{
				Tier.StrandRatio = FMath::Clamp(static_cast<float>(StrandRatio), 0.01f, 1.0f);
			}

			double WidthScale = 1.0;
			if (LodObj->TryGetNumberField(TEXT("widthScale"), WidthScale))
			{
				Tier.WidthScale = FMath::Max(static_cast<float>(WidthScale), 0.1f);
			}

			OutData.LODTiers.Add(Tier);
		}
	}

	// Resolve binary path safely within the groom directory
	FString HairbinFilename = TEXT("groom.hairbin");
	FString ManifestHairbinFile;
	if (ManifestObj->TryGetStringField(TEXT("hairbinFile"), ManifestHairbinFile) && !ManifestHairbinFile.IsEmpty())
	{
		const FString CleanName = FPaths::GetCleanFilename(ManifestHairbinFile);
		if (!CleanName.IsEmpty())
		{
			HairbinFilename = CleanName;
		}
	}

	const FString BinPath = FPaths::Combine(ResolvedDir, HairbinFilename);
	if (!FPaths::FileExists(BinPath))
	{
		OutError = FString::Printf(TEXT("Missing groom binary at '%s'"), *BinPath);
		return false;
	}

	TArray<uint8> RawBytes;
	if (!FFileHelper::LoadFileToArray(RawBytes, *BinPath))
	{
		OutError = FString::Printf(TEXT("Failed to read groom binary at '%s'"), *BinPath);
		return false;
	}

	if (RawBytes.Num() < 32)
	{
		OutError = FString::Printf(TEXT("Binary '%s' too small (%d bytes < 32-byte header)"), *BinPath, RawBytes.Num());
		return false;
	}

	const uint8* DataPtr = RawBytes.GetData();
	OutData.Header.Magic = HairBinLoaderInternal::ReadUInt32LE(DataPtr + 0);
	OutData.Header.Version = HairBinLoaderInternal::ReadUInt32LE(DataPtr + 4);
	OutData.Header.NumGuides = HairBinLoaderInternal::ReadUInt32LE(DataPtr + 8);
	OutData.Header.NumStrands = HairBinLoaderInternal::ReadUInt32LE(DataPtr + 12);
	OutData.Header.SegmentsPerStrand = HairBinLoaderInternal::ReadUInt32LE(DataPtr + 16);
	OutData.Header.Flags = HairBinLoaderInternal::ReadUInt32LE(DataPtr + 20);
	OutData.Header.Reserved0 = HairBinLoaderInternal::ReadUInt32LE(DataPtr + 24);
	OutData.Header.Reserved1 = HairBinLoaderInternal::ReadUInt32LE(DataPtr + 28);

	if (OutData.Header.Magic != ExpectedMagic || OutData.Header.Version != ExpectedVersion)
	{
		OutError = FString::Printf(
			TEXT("Invalid .hairbin header in '%s' (magic=0x%08X, version=%u)"),
			*BinPath,
			OutData.Header.Magic,
			OutData.Header.Version);
		return false;
	}

	if (OutData.Header.NumGuides == 0 || OutData.Header.NumStrands == 0 || OutData.Header.SegmentsPerStrand < 2)
	{
		OutError = FString::Printf(
			TEXT("Invalid .hairbin dimensions (guides=%u, strands=%u, segs=%u)"),
			OutData.Header.NumGuides,
			OutData.Header.NumStrands,
			OutData.Header.SegmentsPerStrand);
		return false;
	}

	const uint64 G = static_cast<uint64>(OutData.Header.NumGuides);
	const uint64 S = static_cast<uint64>(OutData.Header.NumStrands);
	const uint64 K = static_cast<uint64>(OutData.Header.SegmentsPerStrand);

	const uint64 ExpectedByteLength =
		32ull
		+ G * K * 16ull  // GuideRest: Float32[G * K * 4]
		+ G * 8ull       // GuideNeighbors: Uint16[G * 4]
		+ S * 8ull       // StrandBindings: Uint16[S * 4]
		+ S * 16ull      // StrandWeights: Float32[S * 4]
		+ S * K * 16ull; // StrandDeltas: Float32[S * K * 4]

	if (static_cast<uint64>(RawBytes.Num()) != ExpectedByteLength)
	{
		OutError = FString::Printf(
			TEXT("Exact byte length mismatch in '%s': actual=%llu, expected=%llu"),
			*BinPath,
			static_cast<uint64>(RawBytes.Num()),
			ExpectedByteLength);
		return false;
	}

	// Cross-check optional manifest numeric fields if provided
	double ManifestVal = 0.0;
	if (ManifestObj->TryGetNumberField(TEXT("numGuides"), ManifestVal)
		&& static_cast<uint64>(ManifestVal) != G)
	{
		OutError = FString::Printf(TEXT("Manifest numGuides (%llu) != binary (%llu)"), static_cast<uint64>(ManifestVal), G);
		return false;
	}
	if (ManifestObj->TryGetNumberField(TEXT("numStrands"), ManifestVal)
		&& static_cast<uint64>(ManifestVal) != S)
	{
		OutError = FString::Printf(TEXT("Manifest numStrands (%llu) != binary (%llu)"), static_cast<uint64>(ManifestVal), S);
		return false;
	}
	if (ManifestObj->TryGetNumberField(TEXT("segmentsPerStrand"), ManifestVal)
		&& static_cast<uint64>(ManifestVal) != K)
	{
		OutError = FString::Printf(TEXT("Manifest segmentsPerStrand (%llu) != binary (%llu)"), static_cast<uint64>(ManifestVal), K);
		return false;
	}
	if (ManifestObj->TryGetNumberField(TEXT("hairbinBytes"), ManifestVal)
		&& static_cast<uint64>(ManifestVal) != ExpectedByteLength)
	{
		OutError = FString::Printf(TEXT("Manifest hairbinBytes (%llu) != binary (%llu)"), static_cast<uint64>(ManifestVal), ExpectedByteLength);
		return false;
	}

	uint64 Offset = 32ull;

	// 1. GuideRest (G * K FVector4f): convert Three.js Y-up meters -> UE5 Z-up centimeters
	const int32 GuideRestCount = static_cast<int32>(G * K);
	OutData.GuideRest.SetNumUninitialized(GuideRestCount);
	for (int32 Index = 0; Index < GuideRestCount; ++Index)
	{
		const float X3 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 0);
		const float Y3 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 4);
		const float Z3 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 8);
		const float SegLenM = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 12);
		Offset += 16ull;

		const FVector3f UEPosCm = ConvertThreeJsMetersToUE5Cm(X3, Y3, Z3);
		OutData.GuideRest[Index] = FVector4f(UEPosCm.X, UEPosCm.Y, UEPosCm.Z, SegLenM * 100.0f);
	}

	// 2. GuideNeighbors (G * 4 uint16)
	const int32 GuideNeighborCount = static_cast<int32>(G * 4ull);
	OutData.GuideNeighbors.SetNumUninitialized(GuideNeighborCount);
	for (int32 Index = 0; Index < GuideNeighborCount; ++Index)
	{
		OutData.GuideNeighbors[Index] = HairBinLoaderInternal::ReadUInt16LE(DataPtr + Offset);
		Offset += 2ull;
	}

	// 3. StrandBindings (S * 4 uint16)
	const int32 StrandBindingCount = static_cast<int32>(S * 4ull);
	OutData.StrandBindings.SetNumUninitialized(StrandBindingCount);
	for (int32 Index = 0; Index < StrandBindingCount; ++Index)
	{
		OutData.StrandBindings[Index] = HairBinLoaderInternal::ReadUInt16LE(DataPtr + Offset);
		Offset += 2ull;
	}

	// 4. StrandWeights (S FVector4f: w0, w1, w2, seed)
	const int32 StrandCountInt = static_cast<int32>(S);
	OutData.StrandWeights.SetNumUninitialized(StrandCountInt);
	for (int32 Index = 0; Index < StrandCountInt; ++Index)
	{
		const float W0 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 0);
		const float W1 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 4);
		const float W2 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 8);
		const float Seed = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 12);
		Offset += 16ull;

		OutData.StrandWeights[Index] = FVector4f(W0, W1, W2, Seed);
	}

	// 5. StrandDeltas (S * K FVector4f): convert Three.js Y-up meters -> UE5 Z-up centimeters
	const int32 StrandDeltaCount = static_cast<int32>(S * K);
	OutData.StrandDeltas.SetNumUninitialized(StrandDeltaCount);
	for (int32 Index = 0; Index < StrandDeltaCount; ++Index)
	{
		const float DX3 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 0);
		const float DY3 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 4);
		const float DZ3 = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 8);
		const float RadiusM = HairBinLoaderInternal::ReadFloatLE(DataPtr + Offset + 12);
		Offset += 16ull;

		const FVector3f UEDeltaCm = ConvertThreeJsMetersToUE5Cm(DX3, DY3, DZ3);
		OutData.StrandDeltas[Index] = FVector4f(UEDeltaCm.X, UEDeltaCm.Y, UEDeltaCm.Z, RadiusM * 100.0f);
	}

	// Expand compact 8-neighbor ring from 4-nearest guide neighbors (matches HairFluidSolver.js)
	constexpr int32 NeighborStride = 8;
	const int32 NumGuidesInt = static_cast<int32>(G);
	OutData.GuideNeighborRing8.Init(-1, NumGuidesInt * NeighborStride);

	for (int32 GuideIdx = 0; GuideIdx < NumGuidesInt; ++GuideIdx)
	{
		TArray<int32, TInlineAllocator<12>> Seen;
		Seen.Add(GuideIdx);
		int32 Count = 0;

		for (int32 i = 0; i < 4; ++i)
		{
			const int32 Nb = static_cast<int32>(OutData.GuideNeighbors[GuideIdx * 4 + i]);
			if (Nb >= 0 && Nb < NumGuidesInt && !Seen.Contains(Nb))
			{
				Seen.Add(Nb);
				OutData.GuideNeighborRing8[GuideIdx * NeighborStride + Count++] = Nb;
			}
		}

		for (int32 i = 0; i < 4 && Count < NeighborStride; ++i)
		{
			const int32 Nb1 = static_cast<int32>(OutData.GuideNeighbors[GuideIdx * 4 + i]);
			if (Nb1 < 0 || Nb1 >= NumGuidesInt)
			{
				continue;
			}
			for (int32 j = 0; j < 4 && Count < NeighborStride; ++j)
			{
				const int32 Nb2 = static_cast<int32>(OutData.GuideNeighbors[Nb1 * 4 + j]);
				if (Nb2 >= 0 && Nb2 < NumGuidesInt && !Seen.Contains(Nb2))
				{
					Seen.Add(Nb2);
					OutData.GuideNeighborRing8[GuideIdx * NeighborStride + Count++] = Nb2;
				}
			}
		}
	}

	return true;
}
