#include "WayfarerHUD.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InventoryComponent.h"
#include "QuestItemPickup.h"
#include "QuestSubsystem.h"
#include "ReputationSubsystem.h"
#include "WayfarerCharacter.h"
#include "WayfarerInteractable.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerHUD)

#define LOCTEXT_NAMESPACE "WayfarerHUD"

namespace WayfarerHUDStyle
{
	static const FLinearColor Ink(0.92f, 0.92f, 0.88f);
	static const FLinearColor Gold(1.f, 0.8f, 0.35f);
	static const FLinearColor Dim(0.65f, 0.65f, 0.62f);
	static const FLinearColor Background(0.f, 0.f, 0.f, 0.72f);
	static constexpr float Padding = 14.f;
}

void AWayfarerHUD::DrawHUD()
{
	Super::DrawHUD();

	AWayfarerCharacter* Player = PlayerOwner ? Cast<AWayfarerCharacter>(PlayerOwner->GetPawn()) : nullptr;
	if (!Canvas || !Player)
	{
		return;
	}

	DrawQuestMarkers();
	DrawMessages(Player);
	if (Player->IsInDialogue())
	{
		DrawDialogue(Player);
		return;
	}
	DrawCrosshairAndPrompt(Player);
	if (Player->IsJournalOpen())
	{
		DrawJournal();
	}
	else if (Player->IsInventoryOpen())
	{
		DrawInventory(Player);
	}
	DrawHelp();
}

float AWayfarerHUD::LineHeight(UFont* Font)
{
	float W = 0.f, H = 0.f;
	GetTextSize(TEXT("Hg"), W, H, Font, TextScale);
	return H + 2.f;
}

TArray<FString> AWayfarerHUD::WrapText(const FString& Text, UFont* Font, float MaxWidth)
{
	TArray<FString> Result;
	TArray<FString> Paragraphs;
	Text.ParseIntoArray(Paragraphs, TEXT("\n"), /*bCullEmpty*/ false);
	for (const FString& Paragraph : Paragraphs)
	{
		TArray<FString> Words;
		Paragraph.ParseIntoArray(Words, TEXT(" "), true);
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			float W = 0.f, H = 0.f;
			GetTextSize(Candidate, W, H, Font, TextScale);
			if (W > MaxWidth && !Line.IsEmpty())
			{
				Result.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Candidate;
			}
		}
		Result.Add(Line);	// Paragraphe vide : ligne vide, voulue.
	}
	return Result;
}

float AWayfarerHUD::DrawPanel(float X, float Y, float Width, const FString& Title, const TArray<FString>& Lines, const FLinearColor& TitleColor)
{
	using namespace WayfarerHUDStyle;
	UFont* TitleFont = GEngine->GetLargeFont();
	UFont* BodyFont = GEngine->GetMediumFont();
	const float Inner = Width - 2.f * Padding;

	TArray<FString> Wrapped;
	for (const FString& Line : Lines)
	{
		Wrapped.Append(WrapText(Line, BodyFont, Inner));
	}
	const float TitleHeight = Title.IsEmpty() ? 0.f : LineHeight(TitleFont) + 6.f;
	const float Height = 2.f * Padding + TitleHeight + Wrapped.Num() * LineHeight(BodyFont);

	DrawRect(Background, X, Y, Width, Height);
	float Cursor = Y + Padding;
	if (!Title.IsEmpty())
	{
		DrawText(Title, TitleColor, X + Padding, Cursor, TitleFont, TextScale);
		Cursor += TitleHeight;
	}
	for (const FString& Line : Wrapped)
	{
		DrawText(Line, Ink, X + Padding, Cursor, BodyFont, TextScale);
		Cursor += LineHeight(BodyFont);
	}
	return Y + Height;
}

void AWayfarerHUD::DrawCrosshairAndPrompt(AWayfarerCharacter* Player)
{
	using namespace WayfarerHUDStyle;
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	DrawRect(Ink, CX - 2.f, CY - 2.f, 4.f, 4.f);

	if (AActor* Target = Player->FindInteractable())
	{
		const FString Prompt = FString::Printf(TEXT("[E] %s"), *IWayfarerInteractable::Execute_GetInteractionText(Target).ToString());
		float W = 0.f, H = 0.f;
		GetTextSize(Prompt, W, H, GEngine->GetMediumFont(), TextScale);
		DrawRect(Background, CX - W * 0.5f - 8.f, CY + 28.f, W + 16.f, H + 8.f);
		DrawText(Prompt, Gold, CX - W * 0.5f, CY + 32.f, GEngine->GetMediumFont(), TextScale);
	}
}

void AWayfarerHUD::DrawQuestMarkers()
{
	using namespace WayfarerHUDStyle;
	if (!PlayerOwner || !PlayerOwner->PlayerCameraManager)
	{
		return;
	}
	const FVector CameraLocation = PlayerOwner->PlayerCameraManager->GetCameraLocation();
	const FVector CameraForward = PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector();

	for (TActorIterator<AQuestItemPickup> It(GetWorld()); It; ++It)
	{
		const FVector Location = It->GetActorLocation() + FVector(0.f, 0.f, 120.f);
		if (FVector::DotProduct(Location - CameraLocation, CameraForward) <= 0.f)
		{
			continue;	// Derrière la caméra.
		}
		const FVector Screen = Project(Location);
		const int32 Meters = FMath::RoundToInt(FVector::Dist(Location, CameraLocation) / 100.f);
		const FString Marker = FString::Printf(TEXT("v %s (%d m)"), *It->GetDisplayName().ToString(), Meters);
		float W = 0.f, H = 0.f;
		GetTextSize(Marker, W, H, GEngine->GetSmallFont(), TextScale);
		const float X = FMath::Clamp(Screen.X - W * 0.5f, 8.f, Canvas->ClipX - W - 8.f);
		const float Y = FMath::Clamp(Screen.Y - H, 8.f, Canvas->ClipY - H - 8.f);
		DrawText(Marker, Gold, X, Y, GEngine->GetSmallFont(), TextScale);
	}
}

void AWayfarerHUD::DrawMessages(AWayfarerCharacter* Player)
{
	using namespace WayfarerHUDStyle;
	float Y = 20.f;
	for (const FWayfarerScreenMessage& Message : Player->GetMessages())
	{
		DrawText(Message.Text.ToString(), Gold, 20.f, Y, GEngine->GetMediumFont(), TextScale);
		Y += LineHeight(GEngine->GetMediumFont());
	}
}

void AWayfarerHUD::DrawDialogue(AWayfarerCharacter* Player)
{
	using namespace WayfarerHUDStyle;
	const FDialogueLine& Line = Player->GetDialogueLine();

	TArray<FString> Lines;
	Lines.Add(Line.Text.ToString());
	Lines.Add(FString());
	for (int32 I = 0; I < Line.Options.Num(); ++I)
	{
		Lines.Add(FString::Printf(TEXT("%d. %s"), I + 1, *Line.Options[I].Text.ToString()));
	}

	const float Width = FMath::Min(900.f, Canvas->ClipX - 40.f);
	const float X = (Canvas->ClipX - Width) * 0.5f;
	// Hauteur estimée pour coller le panneau en bas : on mesure d'abord.
	TArray<FString> Measure;
	for (const FString& L : Lines)
	{
		Measure.Append(WrapText(L, GEngine->GetMediumFont(), Width - 2.f * Padding));
	}
	const float Height = 2.f * Padding + LineHeight(GEngine->GetLargeFont()) + 6.f + Measure.Num() * LineHeight(GEngine->GetMediumFont());
	DrawPanel(X, Canvas->ClipY - Height - 30.f, Width, Line.Speaker.ToString(), Lines, Gold);
}

void AWayfarerHUD::DrawJournal()
{
	using namespace WayfarerHUDStyle;
	const UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	const UReputationSubsystem* Reputation = GetGameInstance()->GetSubsystem<UReputationSubsystem>();
	TArray<FString> Lines;
	const TArray<FQuestInstance> Active = Quests ? Quests->GetActiveQuests() : TArray<FQuestInstance>();
	if (Active.IsEmpty())
	{
		Lines.Add(LOCTEXT("NoQuest", "Aucune quête en cours.").ToString());
	}
	for (const FQuestInstance& Quest : Active)
	{
		Lines.Add(FString::Printf(TEXT("> %s (%s)"), *Quests->GetQuestTitle(Quest).ToString(),
			*UQuestSubsystem::GetDifficultyDisplayName(Quest.Difficulty).ToString()));
		Lines.Add(Quests->GetQuestDescription(Quest).ToString());
		const int32 Rep = Reputation ? Reputation->GetReputation(Quest.GiverFaction) : 0;
		Lines.Add(FText::Format(LOCTEXT("QuestMeta", "Commanditaire : {0} - Temps restant : {1} h - Réputation : {2}"),
			FText::FromString(Quest.GiverName),
			FText::AsNumber(FMath::Max(0, FMath::FloorToInt(Quests->GetRemainingHours(Quest)))),
			FText::AsNumber(Rep)).ToString());
		Lines.Add(FString());
	}
	const float Width = FMath::Min(700.f, Canvas->ClipX - 40.f);
	DrawPanel((Canvas->ClipX - Width) * 0.5f, 90.f, Width, LOCTEXT("Journal", "Journal (J)").ToString(), Lines, Gold);
}

void AWayfarerHUD::DrawInventory(AWayfarerCharacter* Player)
{
	using namespace WayfarerHUDStyle;
	const UInventoryComponent* Inventory = Player->GetInventory();
	TArray<FString> Lines;
	Lines.Add(FText::Format(LOCTEXT("Gold", "Or : {0}"), FText::AsNumber(Inventory ? Inventory->GetGold() : 0)).ToString());
	Lines.Add(FString());
	if (!Inventory || Inventory->GetItems().IsEmpty())
	{
		Lines.Add(LOCTEXT("Empty", "Sac vide.").ToString());
	}
	else
	{
		for (const FInventoryItem& Item : Inventory->GetItems())
		{
			FString Entry = Item.Count > 1 ? FString::Printf(TEXT("%d x %s"), Item.Count, *Item.DisplayName.ToString()) : Item.DisplayName.ToString();
			if (Item.bQuestItem)
			{
				Entry += LOCTEXT("QuestItem", "  (objet de quête)").ToString();
			}
			Lines.Add(Entry);
		}
	}
	const float Width = FMath::Min(520.f, Canvas->ClipX - 40.f);
	DrawPanel((Canvas->ClipX - Width) * 0.5f, 90.f, Width, LOCTEXT("Inventory", "Inventaire (I)").ToString(), Lines, Gold);
}

void AWayfarerHUD::DrawHelp()
{
	using namespace WayfarerHUDStyle;
	const FString Help = LOCTEXT("Help", "ZQSD/WASD : marcher   E : utiliser / parler   J : journal   I : inventaire").ToString();
	DrawText(Help, Dim, 20.f, Canvas->ClipY - LineHeight(GEngine->GetSmallFont()) - 12.f, GEngine->GetSmallFont(), TextScale);
}

#undef LOCTEXT_NAMESPACE
