#pragma once

#include "CoreMinimal.h"
#include "WayfarerDialogue.generated.h"

USTRUCT(BlueprintType)
struct WAYFARER_API FDialogueOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText Text;

	/** Ce que fait le choix, interprété par l'interlocuteur (Accept, Complete, Close...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName Action;
};

/** Une réplique et les réponses possibles (choisies avec les touches 1, 2, 3). */
USTRUCT(BlueprintType)
struct WAYFARER_API FDialogueLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText Speaker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	TArray<FDialogueOption> Options;

	void AddOption(const FText& OptionText, FName Action)
	{
		FDialogueOption& Option = Options.AddDefaulted_GetRef();
		Option.Text = OptionText;
		Option.Action = Action;
	}
};
