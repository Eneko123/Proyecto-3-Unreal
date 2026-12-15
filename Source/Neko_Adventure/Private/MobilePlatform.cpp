// Fill out your copyright notice in the Description page of Project Settings.


#include "MobilePlatform.h"

#include "Components/BoxComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

// Sets default values
AMobilePlatform::AMobilePlatform()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent = Raiz;

	Malla = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Malla"));
	Malla->SetupAttachment(Raiz);
	Malla->SetMobility(EComponentMobility::Movable);

	// Malla por defecto (cubo del motor) para poder probar sin asignar nada
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CuboFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CuboFinder.Succeeded())
	{
		Malla->SetStaticMesh(CuboFinder.Object);
		Malla->SetRelativeScale3D(FVector(3.f, 3.f, 0.3f));
	}

	// Trigger sobre la plataforma (hijo de la malla para que la siga)
	// Ajusta tamaño y posición si cambias la malla o su escala.
	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Malla);
	Trigger->SetBoxExtent(FVector(50.f, 50.f, 20.f));
	Trigger->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Trigger->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));

	// El spline cuelga de la raíz fija, así no se mueve con la plataforma
	Ruta = CreateDefaultSubobject<USplineComponent>(TEXT("Ruta"));
	Ruta->SetupAttachment(Raiz);
}

void AMobilePlatform::BeginPlay()
{
	Super::BeginPlay();

	PosicionInicialLocal = Malla->GetRelativeLocation();

	if (bUsarSpline)
	{
		Longitud = Ruta->GetSplineLength();
		bBucle = Ruta->IsClosedLoop();
	}
	else
	{
		Longitud = Destino.Size();
		bBucle = false;
	}

	bPuedeMoverse = bMover && Longitud > KINDA_SMALL_NUMBER;
	DistanciaActual = 0.f;
	Sentido = 1.f;
	PausaRestante = 0.f;

	// Colocar la malla en el punto de partida (en spline: primer punto)
	AplicarPosicion();

	// Activación al pisar
	if (bActivarAlPisar)
	{
		bActiva = false;
		Trigger->OnComponentBeginOverlap.AddDynamic(this, &AMobilePlatform::AlEmpezarOverlap);
	}
	else
	{
		bActiva = true;
		Trigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// Sin nada que hacer, no gastamos Tick
	SetActorTickEnabled(bActiva && (bPuedeMoverse || bRotar));
}

void AMobilePlatform::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bActiva)
	{
		return;
	}

	if (bRotar)
	{
		ActualizarRotacion(DeltaTime);
	}

	if (bPuedeMoverse)
	{
		ActualizarDesplazamiento(DeltaTime);
	}
}

void AMobilePlatform::AlEmpezarOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bActiva && Cast<ACharacter>(OtherActor))
	{
		Activar();
	}
}

void AMobilePlatform::Activar()
{
	bActiva = true;
	SetActorTickEnabled(bPuedeMoverse || bRotar);
}

void AMobilePlatform::ActualizarDesplazamiento(float DeltaTime)
{
	// Esperando en un extremo
	if (PausaRestante > 0.f)
	{
		PausaRestante -= DeltaTime;
		return;
	}

	DistanciaActual += Sentido * Velocidad * DeltaTime;

	if (bBucle)
	{
		// Spline cerrado: da vueltas sin invertir el sentido
		DistanciaActual = FMath::Fmod(DistanciaActual, Longitud);
	}
	else if (DistanciaActual >= Longitud)
	{
		DistanciaActual = Longitud;
		Sentido = -1.f;
		PausaRestante = bPausaEnExtremos ? TiempoPausa : 0.f;
	}
	else if (DistanciaActual <= 0.f)
	{
		DistanciaActual = 0.f;
		Sentido = 1.f;
		PausaRestante = bPausaEnExtremos ? TiempoPausa : 0.f;
	}

	AplicarPosicion();
}

void AMobilePlatform::ActualizarRotacion(float DeltaTime)
{
	Malla->AddLocalRotation(VelocidadRotacion * DeltaTime);
}

void AMobilePlatform::AplicarPosicion()
{
	if (!bPuedeMoverse)
	{
		return;
	}

	if (bUsarSpline)
	{
		const FVector Pos = Ruta->GetLocationAtDistanceAlongSpline(DistanciaActual, ESplineCoordinateSpace::World);
		Malla->SetWorldLocation(Pos);
	}
	else
	{
		const float Alpha = DistanciaActual / Longitud;
		Malla->SetRelativeLocation(PosicionInicialLocal + Destino * Alpha);
	}
}