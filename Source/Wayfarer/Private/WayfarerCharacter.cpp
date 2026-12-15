#include "WayfarerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "RPGGameplayTags.h"
#include "SkillComponent.h"
#include "WayfarerInteractable.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerCharacter)

AWayfarerCharacter::AWayfarerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
}

void AWayfarerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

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
}

void AWayfarerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddMovementInput(GetActorForwardVector(), Axis.Y);
	AddMovementInput(GetActorRightVector(), Axis.X);
}

void AWayfarerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AWayfarerCharacter::Interact()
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
			IWayfarerInteractable::Execute_Interact(Target, this);
		}
	}
}

void AWayfarerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	GetSkills()->NotifySkillUsed(RPGTags::Skill_Jumping, 0.5f);
}

void AWayfarerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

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
