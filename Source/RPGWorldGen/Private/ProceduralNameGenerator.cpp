#include "ProceduralNameGenerator.h"

namespace
{
	const TCHAR* Starts[] = { TEXT("Ar"), TEXT("Bel"), TEXT("Cor"), TEXT("Dun"), TEXT("El"), TEXT("Fen"), TEXT("Gal"), TEXT("Har"),
		TEXT("Is"), TEXT("Kel"), TEXT("Lor"), TEXT("Mar"), TEXT("Nor"), TEXT("Os"), TEXT("Ral"), TEXT("Sel"), TEXT("Tor"),
		TEXT("Ul"), TEXT("Vey"), TEXT("Wyn"), TEXT("Bram"), TEXT("Cal"), TEXT("Thal"), TEXT("Quen") };
	const TCHAR* Middles[] = { TEXT("a"), TEXT("e"), TEXT("i"), TEXT("o"), TEXT("an"), TEXT("en"), TEXT("ar"), TEXT("il"), TEXT("or"), TEXT("um") };
	const TCHAR* PlaceEnds[] = { TEXT("ford"), TEXT("holm"), TEXT("wick"), TEXT("mere"), TEXT("gate"), TEXT("stead"), TEXT("moor"),
		TEXT("fall"), TEXT("reach"), TEXT("haven"), TEXT("brook"), TEXT("crest"), TEXT("dale") };
	const TCHAR* RegionEnds[] = { TEXT("ia"), TEXT("mark"), TEXT("land"), TEXT("ore"), TEXT("eth"), TEXT("ara") };
	const TCHAR* PersonEnds[] = { TEXT("ric"), TEXT("wen"), TEXT("dor"), TEXT("lys"), TEXT("mund"), TEXT("ra"), TEXT("in"), TEXT("eth"), TEXT("as") };
	const TCHAR* DungeonKinds[] = { TEXT("Crypte"), TEXT("Ruines"), TEXT("Grotte"), TEXT("Tour"), TEXT("Forteresse"),
		TEXT("Mine"), TEXT("Catacombes"), TEXT("Repaire"), TEXT("Prison"), TEXT("Sanctuaire") };
	const TCHAR* TempleKinds[] = { TEXT("Temple"), TEXT("Chapelle"), TEXT("Monastère"), TEXT("Abbaye") };

	template <int32 N>
	const TCHAR* Pick(FRandomStream& Stream, const TCHAR* (&Array)[N])
	{
		return Array[Stream.RandRange(0, N - 1)];
	}
}

FString FProceduralNameGenerator::MakePlaceName(FRandomStream& Stream)
{
	FString Name = Pick(Stream, Starts);
	if (Stream.FRand() < 0.4f)
	{
		Name += Pick(Stream, Middles);
	}
	Name += Pick(Stream, PlaceEnds);
	return Name;
}

FString FProceduralNameGenerator::MakeRegionName(FRandomStream& Stream)
{
	return FString(Pick(Stream, Starts)) + Pick(Stream, Middles) + Pick(Stream, RegionEnds);
}

FString FProceduralNameGenerator::MakePersonName(FRandomStream& Stream)
{
	FString First = FString(Pick(Stream, Starts)) + Pick(Stream, PersonEnds);
	FString Last = MakePlaceName(Stream);
	return First + TEXT(" ") + Last;
}

FString FProceduralNameGenerator::MakeDungeonName(FRandomStream& Stream)
{
	return FString(Pick(Stream, DungeonKinds)) + TEXT(" de ") + MakePlaceName(Stream);
}

FString FProceduralNameGenerator::MakeTempleName(FRandomStream& Stream)
{
	return FString(Pick(Stream, TempleKinds)) + TEXT(" de ") + MakePlaceName(Stream);
}
