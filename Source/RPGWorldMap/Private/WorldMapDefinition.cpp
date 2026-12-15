#include "WorldMapDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include UE_INLINE_GENERATED_CPP_BY_NAME(WorldMapDefinition)

FName FLocationContext::GetDeltaScope() const
{
	if (bIsEncounter)
	{
		return FName(TEXT("Encounter"));
	}
	if (!HiddenSiteId.IsNone())
	{
		return FName(*FString::Printf(TEXT("Search_%s"), *HiddenSiteId.ToString()));
	}
	return LocationId;
}

#if WITH_EDITOR
EDataValidationResult UWorldMapDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Error = [&](const FString& Message)
	{
		Context.AddError(FText::FromString(Message));
		Result = EDataValidationResult::Invalid;
	};

	TSet<FName> RegionIds;
	for (const FMapRegionDef& Region : Regions)
	{
		if (Region.Id.IsNone() || RegionIds.Contains(Region.Id))
		{
			Error(FString::Printf(TEXT("Région : Id vide ou en double (%s)."), *Region.Id.ToString()));
		}
		RegionIds.Add(Region.Id);
	}

	TSet<FName> LocationIds;
	for (const FMapLocationDef& Location : Locations)
	{
		if (Location.Id.IsNone() || LocationIds.Contains(Location.Id))
		{
			Error(FString::Printf(TEXT("Lieu : Id vide ou en double (%s)."), *Location.Id.ToString()));
		}
		LocationIds.Add(Location.Id);

		if (!RegionIds.Contains(Location.Region))
		{
			Error(FString::Printf(TEXT("Lieu %s : région inconnue (%s)."), *Location.Id.ToString(), *Location.Region.ToString()));
		}
		if (Location.MapPosition.X < 0.0 || Location.MapPosition.Y < 0.0
			|| Location.MapPosition.X > MapSizeKm.X || Location.MapPosition.Y > MapSizeKm.Y)
		{
			Error(FString::Printf(TEXT("Lieu %s : position hors de la carte."), *Location.Id.ToString()));
		}
	}

	for (const FMapRouteDef& Route : Routes)
	{
		if (!LocationIds.Contains(Route.From) || !LocationIds.Contains(Route.To) || Route.From == Route.To)
		{
			Error(FString::Printf(TEXT("Route invalide : %s -> %s."), *Route.From.ToString(), *Route.To.ToString()));
		}
	}

	const FMapLocationDef* Start = Locations.FindByPredicate([this](const FMapLocationDef& L) { return L.Id == StartLocation; });
	if (!Start)
	{
		Error(TEXT("StartLocation ne désigne aucun lieu."));
	}
	else if (Start->Visibility != EMapVisibility::Known)
	{
		Error(TEXT("Le lieu de départ doit être visible (Known)."));
	}

	// Le brouillard doit rester l'exception.
	int32 HiddenCount = 0;
	for (const FMapLocationDef& Location : Locations)
	{
		HiddenCount += Location.Visibility == EMapVisibility::Hidden ? 1 : 0;
	}
	if (Locations.Num() > 0 && HiddenCount * 2 > Locations.Num())
	{
		Context.AddWarning(FText::FromString(TEXT("Plus de la moitié des lieux sont cachés au départ.")));
	}

	return Result;
}
#endif
