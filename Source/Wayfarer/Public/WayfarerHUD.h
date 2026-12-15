#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "WayfarerHUD.generated.h"

class AWayfarerCharacter;
class UFont;

/**
 * Interface du MVP, dessinée directement (pas de widget UMG à créer) :
 * viseur, action possible, dialogue, journal des quêtes, inventaire,
 * messages, et repère vers les objets de quête.
 * À remplacer par de l'UMG quand la direction artistique sera fixée.
 */
UCLASS()
class WAYFARER_API AWayfarerHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	/** Facteur appliqué aux textes (écrans 4K...). */
	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	float TextScale = 1.f;

private:
	void DrawCrosshairAndPrompt(AWayfarerCharacter* Player);
	void DrawQuestMarkers();
	void DrawMessages(AWayfarerCharacter* Player);
	void DrawDialogue(AWayfarerCharacter* Player);
	void DrawJournal();
	void DrawInventory(AWayfarerCharacter* Player);
	void DrawHelp();

	/** Panneau : fond, titre, puis lignes (coupées à la largeur). Renvoie le bas du panneau. */
	float DrawPanel(float X, float Y, float Width, const FString& Title, const TArray<FString>& Lines, const FLinearColor& TitleColor);

	/** Coupe un texte (avec ses \n) en lignes qui tiennent dans MaxWidth. */
	TArray<FString> WrapText(const FString& Text, UFont* Font, float MaxWidth);
	float LineHeight(UFont* Font);
};
