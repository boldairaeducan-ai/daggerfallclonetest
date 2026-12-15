#include "WayfarerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InventoryComponent.h"
#include "RPGGameplayTags.h"
#include "SkillComponent.h"
#include "WayfarerInteractable.h"
#include "WayfarerNPC.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerCharacter)

AWayfarerCharacter::AWayfarerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));

	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
}

void AWayfarerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	CreateDefaultInput();

	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && DefaultMappingContext)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Input->AddMappingContext(DefaultMappingContext, 0);
		}
	}
	LastLocation = GetActorLocation();
}

void AWayfarerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	CreateDefaultInput();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}
	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AWayfarerCharacter::Move);
	}
	if (LookAction)
	{
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AWayfarerCharacter::Look);
	}
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}
	if (InteractAction)
	{
		Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AWayfarerCharacter::Interact);
	}
	if (JournalAction)
	{
		Input->BindAction(JournalAction, ETriggerEvent::Started, this, &AWayfarerCharacter::ToggleJournal);
	}
	if (InventoryAction)
	{
		Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &AWayfarerCharacter::ToggleInventory);
	}
	if (CloseAction)
	{
		Input->BindAction(CloseAction, ETriggerEvent::Started, this, &AWayfarerCharacter::EndDialogue);
	}
	using FChoiceHandler = void (AWayfarerCharacter::*)();
	const FChoiceHandler ChoiceHandlers[] = { &AWayfarerCharacter::Choose1, &AWayfarerCharacter::Choose2, &AWayfarerCharacter::Choose3, &AWayfarerCharacter::Choose4 };
	for (int32 I = 0; I < ChoiceActions.Num() && I < static_cast<int32>(UE_ARRAY_COUNT(ChoiceHandlers)); ++I)
	{
		if (ChoiceActions[I])
		{
			Input->BindAction(ChoiceActions[I], ETriggerEvent::Started, this, ChoiceHandlers[I]);
		}
	}
}

void AWayfarerCharacter::Move(const FInputActionValue& Value)
{
	if (IsInDialogue())
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	AddMovementInput(GetActorForwardVector(), Axis.Y);
	AddMovementInput(GetActorRightVector(), Axis.X);
}

void AWayfarerCharacter::Look(const FInputActionValue& Value)
{
	if (IsInDialogue())
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AWayfarerCharacter::Interact()
{
	if (IsInDialogue())
	{
		return;
	}
	if (AActor* Target = FindInteractable())
	{
		IWayfarerInteractable::Execute_Interact(Target, this);
	}
}

AActor* AWayfarerCharacter::FindInteractable() const
{
	const FVector Start = FirstPersonCamera->GetComponentLocation();
	const FVector End = Start + FirstPersonCamera->GetForwardVector() * InteractionDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(WayfarerInteract), false, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		AActor* Target = Hit.GetActor();
		if (Target && Target->Implements<UWayfarerInteractable>())
		{
			return Target;
		}
	}
	return nullptr;
}

void AWayfarerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	GetSkills()->NotifySkillUsed(RPGTags::Skill_Jumping, 0.5f);
}

void AWayfarerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const double Now = GetWorld()->GetTimeSeconds();
	Messages.RemoveAll([Now](const FWayfarerScreenMessage& M) { return M.ExpireTime <= Now; });
	if (const AWayfarerNPC* Partner = DialoguePartner.Get())
	{
		if (FVector::Dist(Partner->GetActorLocation(), GetActorLocation()) > DialogueMaxDistance)
		{
			EndDialogue();
		}
	}

	// Athlétisme : entraîné en se déplaçant au sol (pas en tombant, pas en nageant).
	const FVector Location = GetActorLocation();
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement->IsMovingOnGround())
	{
		DistanceSinceAthleticsUse += FVector::Dist2D(Location, LastLocation);
		if (DistanceSinceAthleticsUse >= AthleticsDistancePerUse)
		{
			DistanceSinceAthleticsUse -= AthleticsDistancePerUse;
			GetSkills()->NotifySkillUsed(RPGTags::Skill_Athletics, 0.5f);
		}
	}
	else if (Movement->IsSwimming())
	{
		DistanceSinceAthleticsUse += FVector::Dist(Location, LastLocation);
		if (DistanceSinceAthleticsUse >= AthleticsDistancePerUse)
		{
			DistanceSinceAthleticsUse -= AthleticsDistancePerUse;
			GetSkills()->NotifySkillUsed(RPGTags::Skill_Swimming, 0.5f);
		}
	}
	LastLocation = Location;
}

// --- Dialogue ----------------------------------------------------------------

void AWayfarerCharacter::StartDialogue(AWayfarerNPC* Partner, const FDialogueLine& Line)
{
	DialoguePartner = Partner;
	DialogueLine = Line;
	bJournalOpen = false;
	bInventoryOpen = false;
}

void AWayfarerCharacter::ChooseDialogueOption(int32 Index)
{
	AWayfarerNPC* Partner = DialoguePartner.Get();
	if (!Partner || !DialogueLine.Options.IsValidIndex(Index))
	{
		return;
	}
	const FName Action = DialogueLine.Options[Index].Action;
	FDialogueLine Next;
	if (Partner->HandleDialogueChoice(this, Action, Next))
	{
		DialogueLine = Next;
	}
	else
	{
		EndDialogue();
	}
}

void AWayfarerCharacter::EndDialogue()
{
	DialoguePartner.Reset();
	DialogueLine = FDialogueLine();
}

// --- Interface ---------------------------------------------------------------

void AWayfarerCharacter::ShowMessage(const FText& Text, float Duration)
{
	FWayfarerScreenMessage& Message = Messages.AddDefaulted_GetRef();
	Message.Text = Text;
	Message.ExpireTime = GetWorld()->GetTimeSeconds() + Duration;
	// Garder les plus récents.
	if (Messages.Num() > 5)
	{
		Messages.RemoveAt(0);
	}
}

void AWayfarerCharacter::ToggleJournal()
{
	bJournalOpen = !bJournalOpen && !IsInDialogue();
	bInventoryOpen = false;
}

void AWayfarerCharacter::ToggleInventory()
{
	bInventoryOpen = !bInventoryOpen && !IsInDialogue();
	bJournalOpen = false;
}

// --- Entrées par défaut ------------------------------------------------------

namespace
{
	UInputAction* MakeInputAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = Type;
		return Action;
	}

	/** Touche de déplacement : W/S donnent l'axe Y, A/D l'axe X ; Negate pour les sens négatifs. */
	void MapMoveKey(UInputMappingContext* Context, const UInputAction* Action, const FKey& Key, bool bYAxis, bool bNegate)
	{
		FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);
		if (bYAxis)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
		}
	}
}

void AWayfarerCharacter::CreateDefaultInput()
{
	if (DefaultMappingContext)
	{
		return;	// Assets renseignés dans un Blueprint enfant : on n'y touche pas.
	}

	UInputMappingContext* Context = NewObject<UInputMappingContext>(this, TEXT("IMC_WayfarerDefault"));
	MoveAction = MakeInputAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeInputAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = MakeInputAction(this, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	InteractAction = MakeInputAction(this, TEXT("IA_Interact"), EInputActionValueType::Boolean);
	JournalAction = MakeInputAction(this, TEXT("IA_Journal"), EInputActionValueType::Boolean);
	InventoryAction = MakeInputAction(this, TEXT("IA_Inventory"), EInputActionValueType::Boolean);
	CloseAction = MakeInputAction(this, TEXT("IA_Close"), EInputActionValueType::Boolean);

	// QWERTY (WASD) et AZERTY (ZQSD) : les deux fonctionnent.
	MapMoveKey(Context, MoveAction, EKeys::W, true, false);
	MapMoveKey(Context, MoveAction, EKeys::Z, true, false);
	MapMoveKey(Context, MoveAction, EKeys::S, true, true);
	MapMoveKey(Context, MoveAction, EKeys::D, false, false);
	MapMoveKey(Context, MoveAction, EKeys::A, false, true);
	MapMoveKey(Context, MoveAction, EKeys::Q, false, true);

	FEnhancedActionKeyMapping& LookMapping = Context->MapKey(LookAction, EKeys::Mouse2D);
	UInputModifierNegate* InvertPitch = NewObject<UInputModifierNegate>(Context);
	InvertPitch->bX = false;
	InvertPitch->bZ = false;
	LookMapping.Modifiers.Add(InvertPitch);

	Context->MapKey(JumpAction, EKeys::SpaceBar);
	Context->MapKey(InteractAction, EKeys::E);
	Context->MapKey(JournalAction, EKeys::J);
	Context->MapKey(InventoryAction, EKeys::I);
	Context->MapKey(CloseAction, EKeys::BackSpace);
	Context->MapKey(CloseAction, EKeys::Escape);

	const FKey ChoiceKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	const FKey ChoicePadKeys[] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour };
	ChoiceActions.Reset();
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(ChoiceKeys)); ++I)
	{
		UInputAction* Choice = MakeInputAction(this, *FString::Printf(TEXT("IA_Choice%d"), I + 1), EInputActionValueType::Boolean);
		Context->MapKey(Choice, ChoiceKeys[I]);
		Context->MapKey(Choice, ChoicePadKeys[I]);
		ChoiceActions.Add(Choice);
	}

	DefaultMappingContext = Context;
}
