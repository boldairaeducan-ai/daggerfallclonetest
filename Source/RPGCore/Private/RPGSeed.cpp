#include "RPGSeed.h"

#include "Misc/Crc.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RPGSeed)

uint32 FRPGSeed::Mix(uint32 H)
{
	H ^= H >> 16;
	H *= 0x85ebca6bu;
	H ^= H >> 13;
	H *= 0xc2b2ae35u;
	H ^= H >> 16;
	return H;
}

uint32 FRPGSeed::Hash(int32 WorldSeed, FIntPoint Cell, uint32 Salt)
{
	uint32 H = Mix(static_cast<uint32>(WorldSeed));
	H = Mix(H ^ (static_cast<uint32>(Cell.X) * 0x9E3779B1u));
	H = Mix(H ^ (static_cast<uint32>(Cell.Y) * 0x85EBCA77u));
	H = Mix(H ^ (Salt * 0xC2B2AE3Du));
	return H;
}

FRandomStream FRPGSeed::MakeStream(int32 WorldSeed, FIntPoint Cell, uint32 Salt)
{
	return FRandomStream(static_cast<int32>(Hash(WorldSeed, Cell, Salt)));
}

FGuid FRPGSeed::MakeStableId(int32 WorldSeed, FIntPoint Cell, uint32 Salt, uint32 Index)
{
	const uint32 A = Hash(WorldSeed, Cell, Salt);
	const uint32 B = Mix(A ^ (Index * 0x27D4EB2Fu));
	const uint32 C = Mix(B ^ 0x165667B1u);
	const uint32 D = Mix(C ^ Index);
	return FGuid(A, B, C, D);
}

uint32 FRPGSeed::NameKey(FName Name)
{
	// Les FName ne tiennent pas compte de la casse : on normalise avant de hacher.
	return FCrc::StrCrc32(*Name.ToString().ToLower());
}

uint32 FRPGSeed::Hash(int32 WorldSeed, FName Key, uint32 Salt)
{
	return Hash(WorldSeed, FIntPoint(static_cast<int32>(NameKey(Key)), 0x4E414D45), Salt);
}

FRandomStream FRPGSeed::MakeStream(int32 WorldSeed, FName Key, uint32 Salt)
{
	return FRandomStream(static_cast<int32>(Hash(WorldSeed, Key, Salt)));
}

FRandomStream URPGSeedLibrary::MakeSeededStream(int32 WorldSeed, FIntPoint Cell, int32 Salt)
{
	return FRPGSeed::MakeStream(WorldSeed, Cell, static_cast<uint32>(Salt));
}

FGuid URPGSeedLibrary::MakeStableId(int32 WorldSeed, FIntPoint Cell, int32 Salt, int32 Index)
{
	return FRPGSeed::MakeStableId(WorldSeed, Cell, static_cast<uint32>(Salt), static_cast<uint32>(Index));
}
