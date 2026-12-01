// Fill out your copyright notice in the Description page of Project Settings.

#include "Interactuables.h"
#include "Components/BoxComponent.h"
#include "Engine/DamageEvents.h" // NUEVO: para TakeDamage
#include "JugadorComponent.h" // para comprobar que quien entra es el jugador

// Sets default values
AInteractuables::AInteractuables()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	// Crear el BoxComponent y configurarlo como trigger
	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	TriggerBox->InitBoxExtent(FVector(100.f, 100.f, 100.f));
	TriggerBox->SetCollisionProfileName(TEXT("Trigger")); // Usa el perfil "Trigger"
	TriggerBox->SetGenerateOverlapEvents(true);

	RootComponent = TriggerBox;

}

// Called when the game starts or when spawned
void AInteractuables::BeginPlay()
{
	Super::BeginPlay();

	TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AInteractuables::OnOverlapBegin);

	// Buscar el componente según el enum
	FName NombreComp;
	switch (TipoSeleccionado)
	{
	case ETipoInteractuable::Curacion:   NombreComp = TEXT("Curaciones");  break;
	case ETipoInteractuable::Destruible: NombreComp = TEXT("Destruibles"); break;
	case ETipoInteractuable::Moneda:     NombreComp = TEXT("Flores");     break;
	case ETipoInteractuable::HablarNPC:     NombreComp = TEXT("HablarNPC");     break;
	}

	TArray<UInteractuableComponent*> Comps;
	GetComponents<UInteractuableComponent>(Comps);
	for (UInteractuableComponent* C : Comps)
	{
		if (C->GetFName() == NombreComp)
		{
			CompActivo = C;
		}
		else
		{
			// Desactivar los demás para que no hagan nada
			C->Deactivate();
			C->SetComponentTickEnabled(false);
		}
	}
}

// NUEVO
bool AInteractuables::EsJugador(const AActor* Actor) const
{
	return Actor && Actor->FindComponentByClass<UJugadorComponent>() != nullptr;
}

void AInteractuables::OnOverlapBegin(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	// si ya se usó, no hacer nada
	if (bUsado)
	{
		return;
	}

	// NUEVO: los Destruibles no se activan al tocarlos, solo al golpearlos (ver TakeDamage)
	if (TipoSeleccionado == ETipoInteractuable::Destruible)
	{
		return;
	}

	if (!OtherActor || OtherActor == this || !CompActivo)
	{
		return;
	}

	// solo reacciona si quien entra es el jugador
	if (!EsJugador(OtherActor))
	{
		return;
	}

	CompActivo->Ejecutar(OtherActor);

	// los consumibles desaparecen al usarse
	if (SeConsumeAlUsar())
	{
		Consumir();
	}
}

// NUEVO: el ataque del jugador (ApplyDamage) llega aquí
float AInteractuables::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float DanioAplicado = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	// Solo los Destruibles reaccionan al daño, una sola vez y solo si golpea el jugador
	if (TipoSeleccionado != ETipoInteractuable::Destruible || bUsado || !CompActivo)
	{
		return DanioAplicado;
	}

	if (!EsJugador(DamageCauser))
	{
		return DanioAplicado;
	}

	CompActivo->Ejecutar(DamageCauser);
	Consumir();

	return DanioAplicado;
}

void AInteractuables::Consumir()
{
	bUsado = true;
	SetActorHiddenInGame(true);       // deja de verse (todos sus componentes, esfera incluida)
	SetActorEnableCollision(false);   // deja de detectar overlaps y golpes
	SetActorTickEnabled(false);       // deja de hacer Tick
}

bool AInteractuables::SeConsumeAlUsar() const
{
	switch (TipoSeleccionado)
	{
	case ETipoInteractuable::Curacion:   return true;
	case ETipoInteractuable::Moneda:     return true;
	case ETipoInteractuable::Destruible: return true; // NUEVO
	default:                             return false;
	}
}

// Called every frame
void AInteractuables::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}