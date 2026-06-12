#include "Props/TemporalBox.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

ATemporalBox::ATemporalBox()
{
	PrimaryActorTick.bCanEverTick = false;

	BoxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoxMesh"));
	SetRootComponent(BoxMesh);
	BoxMesh->SetSimulatePhysics(true);
	BoxMesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	BoxMesh->SetMobility(EComponentMobility::Movable);
}

void ATemporalBox::BeginPlay()
{
	Super::BeginPlay();
	InitialLocation = GetActorLocation();
	InitialRotation = GetActorRotation();

	// Apply TimelineOwned tint so players recognize paradox boxes
	if (TemporalType == ETemporalObjectType::TimelineOwned && bShowTimelineOwnedVisual)
	{
		BoxMaterialDynamic = BoxMesh->CreateDynamicMaterialInstance(0);
		if (BoxMaterialDynamic)
		{
			BoxMaterialDynamic->SetVectorParameterValue(TEXT("Base Color"), TimelineOwnedColor);
		}
	}
}

void ATemporalBox::ResetToInitialState_Implementation()
{
	// Ghosts are disposable — full reset removes them from the world
	if (bIsGhost) { Destroy(); return; }

	BoxMesh->SetSimulatePhysics(false);
	SetActorLocationAndRotation(InitialLocation, InitialRotation,
		false, nullptr, ETeleportType::ResetPhysics);
	BoxMesh->SetSimulatePhysics(true);
	BoxMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
	BoxMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
}

void ATemporalBox::SaveStateForLoop_Implementation(int32 LoopIndex)
{
	if (bIsGhost) return;

	FObjectInitialState State;
	State.Location = GetActorLocation();
	State.Rotation = GetActorRotation();
	State.LinearVelocity = BoxMesh->GetPhysicsLinearVelocity();
	State.AngularVelocity = BoxMesh->GetPhysicsAngularVelocityInDegrees();
	LoopStates.Add(LoopIndex, State);
}

void ATemporalBox::RestoreStateForLoop_Implementation(int32 LoopIndex)
{
	if (bIsGhost) return;

	const FObjectInitialState* State = LoopStates.Find(LoopIndex);
	if (!State)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[TemporalBox] No saved state for loop %d — was SaveStateForLoop called?"),
			LoopIndex);
		return;
	}

	BoxMesh->SetSimulatePhysics(false);
	SetActorLocationAndRotation(State->Location, State->Rotation,
		false, nullptr, ETeleportType::ResetPhysics);
	BoxMesh->SetSimulatePhysics(true);
	BoxMesh->SetPhysicsLinearVelocity(State->LinearVelocity);
	BoxMesh->SetPhysicsAngularVelocityInDegrees(State->AngularVelocity);

	// Brief emissive flash on restore — visual confirmation of the paradox
	if (BoxMaterialDynamic && bShowTimelineOwnedVisual)
	{
		// Brighten the tint to white briefly, then restore
		// (In practice, use a timeline or timer for a smooth pulse.
		//  For now we just restore the base tint — polish later.)
		BoxMaterialDynamic->SetVectorParameterValue(TEXT("Base Color"), TimelineOwnedColor);
	}

	UE_LOG(LogTemp, Log, TEXT("[TemporalBox] Restored to loop %d state at %s."),
		LoopIndex, *State->Location.ToString());
}

ATemporalBox* ATemporalBox::SpawnGhostForLoop(int32 LoopIndex)
{
	const FObjectInitialState* State = LoopStates.Find(LoopIndex);
	if (!State)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[TemporalBox] SpawnGhostForLoop: No saved state for loop %d on '%s'."),
			LoopIndex, *GetName());
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ATemporalBox* Ghost = GetWorld()->SpawnActor<ATemporalBox>(
		GetClass(),
		FTransform(State->Rotation, State->Location),
		Params);

	if (!Ghost) return nullptr;

	Ghost->bIsGhost = true;
	Ghost->BoxMesh->SetPhysicsLinearVelocity(State->LinearVelocity);
	Ghost->BoxMesh->SetPhysicsAngularVelocityInDegrees(State->AngularVelocity);

	UE_LOG(LogTemp, Log, TEXT("[TemporalBox] Ghost spawned for loop %d at %s."),
		LoopIndex, *State->Location.ToString());

	return Ghost;
}
