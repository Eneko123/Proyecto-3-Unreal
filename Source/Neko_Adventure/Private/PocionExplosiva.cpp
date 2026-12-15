// PocionExplosiva.cpp

#include "PocionExplosiva.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"

APocionExplosiva::APocionExplosiva()
{
	PrimaryActorTick.bCanEverTick = false;

	Colision = CreateDefaultSubobject<USphereComponent>(TEXT("Colision"));
	Colision->InitSphereRadius(20.f);
	Colision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	RootComponent = Colision;

	Malla = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Malla"));
	Malla->SetupAttachment(Colision);
	Malla->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Movimiento = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movimiento"));
	Movimiento->InitialSpeed = 0.f; // la velocidad se calcula en Lanzar()
	Movimiento->MaxSpeed = 0.f;     // sin límite
	Movimiento->bRotationFollowsVelocity = false;
	Movimiento->bShouldBounce = false;
	Movimiento->ProjectileGravityScale = 1.f;
}

void APocionExplosiva::BeginPlay()
{
	Super::BeginPlay();

	// Cuando el proyectil choca con algo (suelo, pared, enemigo...) se detiene y avisa aquí
	Movimiento->OnProjectileStop.AddDynamic(this, &APocionExplosiva::AlPararProyectil);
}

void APocionExplosiva::Lanzar(const FVector& Destino, AActor* Lanzador, TSubclassOf<AActor> ClaseEnemigoFiltro)
{
	UWorld* Mundo = GetWorld();
	if (!Mundo)
	{
		return;
	}

	ClaseEnemigo = ClaseEnemigoFiltro;
	SetOwner(Lanzador);
	SetInstigator(Cast<APawn>(Lanzador));

	// La poción no choca con quien la lanza (ni él con ella)
	if (Lanzador)
	{
		Colision->IgnoreActorWhenMoving(Lanzador, true);
		if (UPrimitiveComponent* RaizLanzador = Cast<UPrimitiveComponent>(Lanzador->GetRootComponent()))
		{
			RaizLanzador->IgnoreActorWhenMoving(this, true);
		}
	}

	// Velocidad inicial para llegar a Destino en TiempoVuelo segundos, con la gravedad del mundo:
	// Destino = Inicio + V*T + 0.5*G*T^2  ->  V = (Destino - Inicio)/T - 0.5*G*T
	const float T = FMath::Max(TiempoVuelo, 0.1f);
	const float Gravedad = Mundo->GetGravityZ() * Movimiento->ProjectileGravityScale;
	const FVector Inicio = GetActorLocation();
	Movimiento->Velocity = (Destino - Inicio) / T - FVector(0.f, 0.f, 0.5f * Gravedad * T);

	// Seguro: si por lo que sea no choca con nada, explota un poco después del tiempo de vuelo
	Mundo->GetTimerManager().SetTimer(TimerSeguridad, this, &APocionExplosiva::Explotar, T + 2.f, false);
}

void APocionExplosiva::AlPararProyectil(const FHitResult& Impacto)
{
	Explotar();
}

void APocionExplosiva::Explotar()
{
	if (bExplotada)
	{
		return;
	}
	bExplotada = true;

	UWorld* Mundo = GetWorld();
	if (!Mundo)
	{
		return;
	}

	FTimerManager& Timers = Mundo->GetTimerManager();
	Timers.ClearTimer(TimerSeguridad);

	// Se queda quieta, invisible y sin colisión; a partir de aquí solo es la "zona de humo"
	Movimiento->StopMovementImmediately();
	Movimiento->Deactivate();
	Malla->SetVisibility(false);
	Colision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const FVector Lugar = GetActorLocation();

	// 1. Daño en área de la explosión (incluye cajas destruibles)
	DanarZona(RadioExplosion, DanioExplosion, true);
	UE_LOG(LogTemp, Log, TEXT("Poción explotó en %s"), *Lugar.ToString());

	if (bMostrarZonas)
	{
		DrawDebugSphere(Mundo, Lugar, RadioExplosion, 24, FColor::Red, false, 1.f);
	}

	AlExplotar(Lugar);

	// 2. Humo: daño cada IntervaloHumo durante DuracionHumo
	AlEmpezarHumo(Lugar);
	Timers.SetTimer(TimerHumo, this, &APocionExplosiva::DanioDeHumo, FMath::Max(IntervaloHumo, 0.05f), true);
	Timers.SetTimer(TimerFinHumo, this, &APocionExplosiva::TerminarHumo, FMath::Max(DuracionHumo, 0.05f), false);
}

void APocionExplosiva::DanioDeHumo()
{
	// El humo solo afecta a personajes, no a objetos
	DanarZona(RadioHumo, DanioHumo, false);

	if (bMostrarZonas)
	{
		DrawDebugSphere(GetWorld(), GetActorLocation(), RadioHumo, 24, FColor::Green, false, IntervaloHumo);
	}
}

void APocionExplosiva::TerminarHumo()
{
	if (UWorld* Mundo = GetWorld())
	{
		Mundo->GetTimerManager().ClearTimer(TimerHumo);
		Mundo->GetTimerManager().ClearTimer(TimerFinHumo);
	}

	AlTerminarHumo();
	Destroy();
}

bool APocionExplosiva::EsObjetivoValido(const AActor* Actor) const
{
	if (!Actor || Actor == this || Actor == GetOwner())
	{
		return false;
	}

	if (const APawn* Pawn = Cast<APawn>(Actor))
	{
		// Nunca daña a un jugador; si hay ClaseEnemigo, solo a esa clase
		if (Pawn->IsPlayerControlled())
		{
			return false;
		}
		return !ClaseEnemigo || Pawn->IsA(ClaseEnemigo);
	}

	// No es un Pawn (p. ej. caja destruible): solo llega aquí si bIncluirObjetos era true
	return true;
}

void APocionExplosiva::DanarZona(float Radio, float Cantidad, bool bIncluirObjetos)
{
	UWorld* Mundo = GetWorld();
	if (!Mundo || Cantidad <= 0.f)
	{
		return;
	}

	FCollisionObjectQueryParams Tipos;
	Tipos.AddObjectTypesToQuery(ECC_Pawn);
	if (bIncluirObjetos)
	{
		Tipos.AddObjectTypesToQuery(ECC_WorldDynamic);
	}

	FCollisionQueryParams Parametros(SCENE_QUERY_STAT(PocionZona), false, this);

	TArray<FOverlapResult> Solapes;
	Mundo->OverlapMultiByObjectType(Solapes, GetActorLocation(), FQuat::Identity, Tipos, FCollisionShape::MakeSphere(Radio), Parametros);

	const APawn* Lanzador = GetInstigator();
	AController* Controlador = Lanzador ? Lanzador->GetController() : nullptr;

	// Un actor puede salir varias veces (varios componentes): solo recibe el daño una vez
	TSet<AActor*> Danados;
	for (const FOverlapResult& Solape : Solapes)
	{
		AActor* Actor = Solape.GetActor();
		if (!Actor || Danados.Contains(Actor) || !EsObjetivoValido(Actor))
		{
			continue;
		}
		Danados.Add(Actor);

		UGameplayStatics::ApplyDamage(Actor, Cantidad, Controlador, this, nullptr);
	}
}