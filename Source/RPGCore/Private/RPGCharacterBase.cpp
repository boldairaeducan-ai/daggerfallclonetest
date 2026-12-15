#include "RPGCharacterBase.h"

#include "AbilitySystemComponent.h"
#include "RPGAttributeSet.h"
#include "RPGClassDefinition.h"
#include "SkillComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RPGCharacterBase)

ARPGCharacterBase::ARPGCharacterBase()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Skills = CreateDefaultSubobject<USkillComponent>(TEXT("Skills"));
	// Sous-objet de l'acteur : l'ASC le trouve et l'enregistre automatiquement.
	Attributes = CreateDefaultSubobject<URPGAttributeSet>(TEXT("Attributes"));
}

UAbilitySystemComponent* ARPGCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void ARPGCharacterBase::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	// Jeu solo : le personnage est à la fois propriétaire et avatar.
	AbilitySystem->InitAbilityActorInfo(this, this);
}

void ARPGCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	for (const TSubclassOf<UGameplayAbility>& Ability : DefaultAbilities)
	{
		GrantAbility(Ability);
	}

	if (DefaultClass && !Skills->GetCharacterClass())
	{
		ApplyCharacterClass(DefaultClass);
	}
}

void ARPGCharacterBase::GrantAbility(TSubclassOf<UGameplayAbility> Ability, int32 Level)
{
	if (Ability)
	{
		AbilitySystem->GiveAbility(FGameplayAbilitySpec(Ability, Level, INDEX_NONE, this));
	}
}

void ARPGCharacterBase::ApplyCharacterClass(const URPGClassDefinition* NewClass)
{
	Skills->InitializeFromClass(NewClass);
	ApplyClassEffects(NewClass);
}

void ARPGCharacterBase::ApplyClassEffects(const URPGClassDefinition* Class)
{
	for (const FActiveGameplayEffectHandle& Handle : ClassEffectHandles)
	{
		AbilitySystem->RemoveActiveGameplayEffect(Handle);
	}
	ClassEffectHandles.Reset();

	if (!Class)
	{
		return;
	}

	for (const FClassTrait& Trait : Class->Traits)
	{
		if (Trait.Effect)
		{
			const FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
			const FActiveGameplayEffectHandle Handle = AbilitySystem->ApplyGameplayEffectToSelf(
				Trait.Effect->GetDefaultObject<UGameplayEffect>(), 1.f, Context);
			if (Handle.IsValid())
			{
				ClassEffectHandles.Add(Handle);
			}
		}
	}
}

void ARPGCharacterBase::OnPreSave()
{
	// FGameplayAttributeData n'a pas de champs SaveGame : on copie les valeurs de base.
	SavedAttributeValues.Reset();
	for (const FGameplayAttribute& Attribute : URPGAttributeSet::GetAllAttributes())
	{
		SavedAttributeValues.Add(AbilitySystem->GetNumericAttributeBase(Attribute));
	}
}

void ARPGCharacterBase::OnPostLoad()
{
	const TArray<FGameplayAttribute>& AllAttributes = URPGAttributeSet::GetAllAttributes();
	const int32 Count = FMath::Min(AllAttributes.Num(), SavedAttributeValues.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		AbilitySystem->SetNumericAttributeBase(AllAttributes[Index], SavedAttributeValues[Index]);
	}

	// Les effets actifs ne sont pas sauvegardés : on réapplique ceux de la classe.
	// Le composant Skills est restauré avant l'acteur (voir URPGSaveSubsystem).
	ApplyClassEffects(Skills->GetCharacterClass());
}
