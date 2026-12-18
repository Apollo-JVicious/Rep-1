#pragma once

#include "CoreMinimal.h"
#include "HairGroomAsset.h"

struct HAIRPHYSICS_API FHairBinHeader
{
	uint32 Magic = 0;
	uint32 Version = 0;
	uint32 NumGuides = 0;
	uint32 NumStrands = 0;
	uint32 SegmentsPerStrand = 0;
	uint32 Flags = 0;
	uint32 Reserved0 = 0;
	uint32 Reserved1 = 0;
};

struct HAIRPHYSICS_API FHairBinParsedData
{
	FHairBinHeader Header;

	FString GroomName;
	FString CurvesObject;
	float PartXCm = 0.0f;

	// Local UE5 Z-up centimeters: X = +Z_3js * 100, Y = +X_3js * 100, Z = +Y_3js * 100, W = segLen * 100
	TArray<FVector4f> GuideRest;

	// Raw 4-nearest guide neighbor indices (size: NumGuides * 4)
	TArray<uint16> GuideNeighbors;

	// Expanded 8-neighbor ring from 4-nearest (size: NumGuides * 8, -1 padded)
	TArray<int32> GuideNeighborRing8;

	// Top-3 guide indices per passive strand + pad (size: NumStrands * 4)
	TArray<uint16> StrandBindings;

	// Skinning weights (w0, w1, w2, seed) per passive strand (size: NumStrands)
	TArray<FVector4f> StrandWeights;

	// Tangent-frame / local rest deltas in UE5 Z-up cm + radius cm in W (size: NumStrands * SegmentsPerStrand)
	TArray<FVector4f> StrandDeltas;

	// Parsed colliders in UE5 local centimeters
	FHairColliderSet ActiveColliders;
	FHairColliderSet FemaleColliders;
	FHairColliderSet MaleColliders;

	TArray<FHairLODTier> LODTiers;

	bool IsValid() const
	{
		return Header.Magic == 0x52494148u
			&& Header.Version == 1u
			&& Header.NumGuides > 0u
			&& Header.NumStrands > 0u
			&& Header.SegmentsPerStrand >= 2u;
	}
};

/**
 * FHairBinLoader
 *
 * Parses StrandFluid 3D groom directories containing `groom.manifest.json` + `groom.hairbin`
 * (magic 0x52494148 'HAIR', version 1), validates exact binary layout, expands the 8-neighbor
 * guide ring, and converts Three.js Y-up meters into Unreal Engine 5 Z-up centimeters.
 */
class HAIRPHYSICS_API FHairBinLoader
{
public:
	static constexpr uint32 ExpectedMagic = 0x52494148u; // 'HAIR'
	static constexpr uint32 ExpectedVersion = 1u;

	static bool LoadFromGroomDirectory(
		const FString& DirectoryPath,
		EHairBodyProfile BodyProfile,
		FHairBinParsedData& OutData,
		FString& OutError);

	static FORCEINLINE FVector ConvertThreeJsMetersToUE5Cm(double X, double Y, double Z)
	{
		return FVector(Z * 100.0, X * 100.0, Y * 100.0);
	}

	static FORCEINLINE FVector3f ConvertThreeJsMetersToUE5Cm(float X, float Y, float Z)
	{
		return FVector3f(Z * 100.0f, X * 100.0f, Y * 100.0f);
	}
};
