#include "RPGSaveable.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RPGSaveable)

FName IRPGSaveable::GetSaveKey() const
{
	const UObject* Object = _getUObject();
	return Object ? Object->GetClass()->GetFName() : NAME_None;
}
