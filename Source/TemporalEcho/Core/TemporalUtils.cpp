#include "Core/TemporalUtils.h"

#include "Characters/EchoCharacter.h"

FString UTemporalUtils::GetActivatorType(AActor* Activator)
{
	return Cast<AEchoCharacter>(Activator) ? TEXT("Echo") : TEXT("Player");
}
