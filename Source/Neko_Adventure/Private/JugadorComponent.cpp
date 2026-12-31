// JugadorComponent.cpp

#include "JugadorComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h" // NUEVO: para usar los timers del dash
#include "DrawDebugHelpers.h"
#include "PocionExplosiva.h"
#include "GameFramework/Pawn.h"
#include "Engine/OverlapResult.h"

UJugadorComponent::UJugadorComponent()
{
	// Este componente no necesita Tick: todo funciona por eventos y timers
	PrimaryComponentTick.bCanEverTick = false;

	// Combo de 3 golpes; el daño sube en cada golpe
	MultiplicadoresCombo = { 1.0f, 1.25f, 1.5f };

	// NUEVO: zarpazos del gato humanoide (yaw positivo = derecha, negativo = izquierda)
	auto CrearArco = [](float AnguloInicio, float AnguloFin, float DesplazamientoLateral)
		{
			FArcoZarpazo Arco;
			Arco.AnguloInicio = AnguloInicio;
			Arco.AnguloFin = AnguloFin;
			Arco.DesplazamientoLateral = DesplazamientoLateral;
			return Arco;
		};

	// Golpe 1: pata izquierda, de izquierda a derecha
	FPasoZarpazo Golpe1;
	Golpe1.Arcos.Add(CrearArco(-80.f, 80.f, -20.f));

	// Golpe 2: pata derecha, de derecha a izquierda
	FPasoZarpazo Golpe2;
	Golpe2.Arcos.Add(CrearArco(80.f, -80.f, 20.f));

	// Golpe 3: las dos patas a la vez, cruzándose
	FPasoZarpazo Golpe3;
	Golpe3.Arcos.Add(CrearArco(-80.f, 80.f, -20.f));
	Golpe3.Arcos.Add(CrearArco(80.f, -80.f, 20.f));

	PasosZarpazo = { Golpe1, Golpe2, Golpe3 };
}

void UJugadorComponent::BeginPlay()
{
	Super::BeginPlay();

	// Empieza con la vida llena
	Vida = VidaMaxima;

	// Estado inicial del combo
	PasoCombo = 0;
	DanioAtaqueActual = Danio;

	// NUEVO: estado inicial del dash
	bHaciendoDash = false;
	bPuedeDash = true;
	bDashAereoUsado = false;

	VidaMaximaBase = VidaMaxima;
	DanioBase = Danio;

	if (AActor* Propietario = GetOwner())
	{
		// El daño aplicado al jugador (ApplyDamage, por ejemplo desde el enemigo) llega aquí
		Propietario->OnTakeAnyDamage.AddDynamic(this, &UJugadorComponent::ManejarDanioRecibido);
	}

	// NUEVO: cuando el personaje aterriza, recupera el dash aéreo (lo que haría "Event On Landed" en Blueprint)
	if (ACharacter* Personaje = GetPersonaje())
	{
		Personaje->LandedDelegate.AddDynamic(this, &UJugadorComponent::ManejarAterrizaje);
	}
}

ACharacter* UJugadorComponent::GetPersonaje() const
{
	return Cast<ACharacter>(GetOwner());
}

float UJugadorComponent::GetPorcentajeVida() const
{
	return VidaMaxima > 0 ? static_cast<float>(Vida) / static_cast<float>(VidaMaxima) : 0.f;
}

int32 UJugadorComponent::GetNumGolpesCombo() const
{
	return FMath::Max(1, MultiplicadoresCombo.Num());
}

void UJugadorComponent::ReiniciarCombo()
{
	PasoCombo = 0;
}

// CAMBIADO: no deja atacar durante el dash
bool UJugadorComponent::IntentarAtacar()
{
	if (!EstaVivo())
	{
		return false;
	}

	// NUEVO: durante el dash no se ataca (equivale a "Can Attack = false" del Blueprint)
	if (bHaciendoDash)
	{
		return false;
	}

	const UWorld* Mundo = GetWorld();
	if (!Mundo)
	{
		return false;
	}

	// Respeta el tiempo de espera entre ataques
	const float Ahora = Mundo->GetTimeSeconds();
	const float TiempoDesdeUltimo = Ahora - TiempoUltimoAtaque;
	if (TiempoDesdeUltimo < TiempoEntreAtaques)
	{
		return false;
	}

	// Si tardaste demasiado o ya hiciste el último golpe, el combo empieza de nuevo
	const int32 NumGolpes = GetNumGolpesCombo();
	if (TiempoDesdeUltimo > VentanaCombo || PasoCombo >= NumGolpes)
	{
		PasoCombo = 0;
	}

	TiempoUltimoAtaque = Ahora;

	// Siguiente golpe del combo y su daño
	++PasoCombo;
	const bool bEsGolpeFinal = PasoCombo >= NumGolpes;
	const float Multiplicador = MultiplicadoresCombo.IsValidIndex(PasoCombo - 1) ? MultiplicadoresCombo[PasoCombo - 1] : 1.f;
	DanioAtaqueActual = FMath::RoundToInt(static_cast<float>(Danio) * Multiplicador);

	UE_LOG(LogTemp, Log, TEXT("Golpe %d/%d del combo (%d de daño)"), PasoCombo, NumGolpes, DanioAtaqueActual);

	// Avisa al Blueprint (animación) y aplica el golpe
	OnAtaque.Broadcast(PasoCombo, bEsGolpeFinal);
	AplicarGolpe();

	return true;
}

// CAMBIADO: ya no es una esfera recta; lanza los zarpazos (arcos) del paso actual del combo
int32 UJugadorComponent::AplicarGolpe()
{
	// Un mismo actor solo recibe daño una vez por golpe, aunque lo alcancen las dos patas
	TSet<AActor*> Golpeados;

	const int32 Indice = PasoCombo - 1;
	if (PasosZarpazo.IsValidIndex(Indice))
	{
		for (const FArcoZarpazo& Arco : PasosZarpazo[Indice].Arcos)
		{
			BarrerArco(Arco, Golpeados);
		}
	}

	return Golpeados.Num();
}

bool UJugadorComponent::EstaAtacando() const
{
	const UWorld* Mundo = GetWorld();
	return Mundo && (Mundo->GetTimeSeconds() - TiempoUltimoAtaque) < TiempoEntreAtaques;
}

// NUEVO: un zarpazo. Recorre un arco delante del jugador con varios barridos de esfera seguidos
void UJugadorComponent::BarrerArco(const FArcoZarpazo& Arco, TSet<AActor*>& Golpeados)
{
	AActor* Propietario = GetOwner();
	UWorld* Mundo = GetWorld();
	if (!Propietario || !Mundo)
	{
		return;
	}

	// El arco gira alrededor del hombro de la pata que ataca
	const FVector Origen = Propietario->GetActorLocation() + Propietario->GetActorRightVector() * Arco.DesplazamientoLateral;
	const FVector Delante = Propietario->GetActorForwardVector();
	const FVector Arriba = FVector::UpVector;

	// Ignora al propio jugador
	FCollisionQueryParams Parametros(SCENE_QUERY_STAT(GolpeJugador), false, Propietario);

	// Busca Pawns (personajes) y objetos dinámicos (cajas destruibles), no paredes ni suelo
	FCollisionObjectQueryParams TiposObjeto;
	TiposObjeto.AddObjectTypesToQuery(ECC_Pawn);
	TiposObjeto.AddObjectTypesToQuery(ECC_WorldDynamic); // NUEVO: para poder golpear los Destruibles (su caja es WorldDynamic)

	const APawn* PawnPropietario = Cast<APawn>(Propietario);
	AController* Controlador = PawnPropietario ? PawnPropietario->GetController() : nullptr;

	const int32 Tramos = FMath::Max(1, MuestrasArco);
	FVector PuntoAnterior = FVector::ZeroVector;

	for (int32 i = 0; i <= Tramos; ++i)
	{
		const float Alpha = static_cast<float>(i) / static_cast<float>(Tramos);
		const float Angulo = FMath::Lerp(Arco.AnguloInicio, Arco.AnguloFin, Alpha);

		// Punto del arco: "delante" girado Angulo grados alrededor del eje vertical
		const FVector Punto = Origen + Delante.RotateAngleAxis(Angulo, Arriba) * AlcanceAtaque;

		if (i > 0)
		{
			TArray<FHitResult> Impactos;
			Mundo->SweepMultiByObjectType(Impactos, PuntoAnterior, Punto, FQuat::Identity, TiposObjeto, FCollisionShape::MakeSphere(RadioGolpe), Parametros);

			// Un mismo actor puede salir varias veces (varios componentes o varios tramos): lo golpeamos solo una vez
			for (const FHitResult& Impacto : Impactos)
			{
				AActor* Actor = Impacto.GetActor();
				if (!Actor || Actor == Propietario || Golpeados.Contains(Actor))
				{
					continue;
				}
				Golpeados.Add(Actor);

				// Usa el daño del paso actual del combo
				UGameplayStatics::ApplyDamage(Actor, static_cast<float>(DanioAtaqueActual), Controlador, Propietario, nullptr);
				UE_LOG(LogTemp, Log, TEXT("El jugador golpeó a %s con %d de daño"), *Actor->GetName(), DanioAtaqueActual);
			}

			if (bMostrarGolpe)
			{
				const FColor Color = Golpeados.Num() > 0 ? FColor::Red : FColor::Yellow;
				DrawDebugLine(Mundo, PuntoAnterior, Punto, Color, false, 1.f, 0, 3.f);
				DrawDebugSphere(Mundo, Punto, RadioGolpe, 8, FColor::Cyan, false, 1.f);
			}
		}

		PuntoAnterior = Punto;
	}
}

// NUEVO: equivale a la función "Dash" del Blueprint de Eneko
bool UJugadorComponent::IntentarDash()
{
	// 1. ¿Se puede hacer dash? (vivo, sin cooldown y sin otro dash en marcha)
	if (!EstaVivo() || !bPuedeDash || bHaciendoDash)
	{
		return false;
	}

	ACharacter* Personaje = GetPersonaje();
	UWorld* Mundo = GetWorld();
	if (!Personaje || !Mundo)
	{
		return false;
	}

	UCharacterMovementComponent* Movimiento = Personaje->GetCharacterMovement();
	if (!Movimiento)
	{
		return false;
	}

	// Branch "Is Falling AND Air Dash Used": en el aire solo hay un dash por salto
	const bool bEnElAire = Movimiento->IsFalling();
	if (bEnElAire && bDashAereoUsado)
	{
		return false;
	}

	// 2. Bloquea estados (los SET de Can Dash, Air Dash Used e Is Dashing)
	bPuedeDash = false;
	bHaciendoDash = true;
	if (bEnElAire)
	{
		// Solo gasta el dash aéreo si de verdad estaba en el aire
		bDashAereoUsado = true;
	}

	// El dash corta el combo
	ReiniciarCombo();

	// 3. Guarda la velocidad vertical: si estaba cayendo, la conserva; si no, usa VelocidadZTrasDash
	const float VelocidadZActual = Movimiento->Velocity.Z;
	VelocidadZGuardada = (VelocidadZActual < 0.f) ? VelocidadZActual : VelocidadZTrasDash;

	// 4. Quita la gravedad durante el dash, guardando la que tenía
	GravedadOriginal = Movimiento->GravityScale;
	Movimiento->GravityScale = 0.f;

	// 5. Dirección: la del input; si no hay input, hacia donde mira el personaje
	FVector Direccion = Personaje->GetLastMovementInputVector();
	Direccion.Z = 0.f;
	if (Direccion.IsNearlyZero(0.1f))
	{
		Direccion = Personaje->GetActorForwardVector();
	}
	// Normalizada: con mando, el stick a medias no hace el dash más corto
	Direccion = Direccion.GetSafeNormal2D();

	// Velocidad = distancia / tiempo, así recorre DistanciaDash en DuracionDash segundos
	const float Duracion = FMath::Max(DuracionDash, 0.01f);
	const float Velocidad = DistanciaDash / Duracion;

	// Launch Character con XY Override y Z Override marcados
	Personaje->LaunchCharacter(Direccion * Velocidad, true, true);

	// 6. Timers: fin del dash y fin del cooldown
	FTimerManager& Timers = Mundo->GetTimerManager();
	Timers.SetTimer(TimerFinDash, this, &UJugadorComponent::TerminarDash, Duracion, false);

	if (CooldownDash > 0.f)
	{
		Timers.SetTimer(TimerCooldownDash, this, &UJugadorComponent::ReiniciarCooldownDash, CooldownDash, false);
	}
	else
	{
		// Sin cooldown: bHaciendoDash ya impide encadenar otro dash hasta que acabe este
		bPuedeDash = true;
	}

	UE_LOG(LogTemp, Log, TEXT("Dash %s (velocidad %.0f)"), bEnElAire ? TEXT("aéreo") : TEXT("en suelo"), Velocidad);

	OnDash.Broadcast();
	return true;
}

// NUEVO: equivale al evento "EndDash" del Blueprint
void UJugadorComponent::TerminarDash()
{
	if (!bHaciendoDash)
	{
		return;
	}
	bHaciendoDash = false;

	// Por si se llama antes de tiempo, cancela el timer pendiente
	if (UWorld* Mundo = GetWorld())
	{
		Mundo->GetTimerManager().ClearTimer(TimerFinDash);
	}

	if (ACharacter* Personaje = GetPersonaje())
	{
		if (UCharacterMovementComponent* Movimiento = Personaje->GetCharacterMovement())
		{
			// Devuelve la gravedad que tenía (no un 1.0 fijo)
			Movimiento->GravityScale = GravedadOriginal;

			// Corta el impulso horizontal y recupera la velocidad vertical guardada
			Movimiento->Velocity = FVector(0.f, 0.f, VelocidadZGuardada);
		}
	}

	OnFinDash.Broadcast();
}

// NUEVO: equivale al evento "ResetDash" del Blueprint
void UJugadorComponent::ReiniciarCooldownDash()
{
	bPuedeDash = true;
}

// NUEVO: al tocar el suelo vuelve a tener dash aéreo
void UJugadorComponent::ManejarAterrizaje(const FHitResult& Hit)
{
	bDashAereoUsado = false;
}

void UJugadorComponent::ManejarDanioRecibido(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	RecibirDanio(FMath::RoundToInt(Damage));
}

void UJugadorComponent::RecibirDanio(int32 Cantidad)
{
	if (!EstaVivo() || Cantidad <= 0)
	{
		return;
	}

	Vida = FMath::Max(0, Vida - Cantidad);
	UE_LOG(LogTemp, Log, TEXT("El jugador recibió %d de daño. Vida restante: %d"), Cantidad, Vida);

	OnDanioRecibido.Broadcast(Cantidad, Vida);

	if (!EstaVivo())
	{
		Morir();
	}
}

// NUEVO (curación): suma vida sin pasar de VidaMaxima. Devuelve cuánta vida se recuperó de verdad
int32 UJugadorComponent::Curar(int32 Cantidad)
{
	// Un jugador muerto no se cura, y una cantidad 0 o negativa no hace nada
	if (!EstaVivo() || Cantidad <= 0)
	{
		return 0;
	}

	const int32 VidaAntes = Vida;
	Vida = FMath::Min(VidaMaxima, Vida + Cantidad);
	const int32 Curado = Vida - VidaAntes;

	if (Curado > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("El jugador se curó %d. Vida actual: %d/%d"), Curado, Vida, VidaMaxima);
		OnCurado.Broadcast(Curado, Vida);
	}

	return Curado;
}

void UJugadorComponent::Morir()
{
	if (bMuerto)
	{
		return;
	}
	bMuerto = true;

	UE_LOG(LogTemp, Warning, TEXT("El jugador ha muerto"));

	ReiniciarCombo();

	// NUEVO: si muere a mitad de dash, lo termina (restaura gravedad) y cancela el cooldown
	TerminarDash(); // NUEVO
	if (UWorld* Mundo = GetWorld()) // NUEVO
	{
		Mundo->GetTimerManager().ClearTimer(TimerCooldownDash); // NUEVO
	}

	OnMuerte.Broadcast();

	if (ACharacter* Personaje = GetPersonaje())
	{
		// Deja de moverse y de responder a los controles (no se destruye)
		Personaje->GetCharacterMovement()->DisableMovement();
		Personaje->DisableInput(Cast<APlayerController>(Personaje->GetController()));
	}
}

// NUEVO: enemigo más cercano dentro de AlcancePocion (nullptr si no hay)
AActor* UJugadorComponent::BuscarEnemigoCercano() const
{
	AActor* Propietario = GetOwner();
	UWorld* Mundo = GetWorld();
	if (!Propietario || !Mundo)
	{
		return nullptr;
	}

	FCollisionObjectQueryParams Tipos(ECC_Pawn);
	FCollisionQueryParams Parametros(SCENE_QUERY_STAT(BuscarEnemigoPocion), false, Propietario);

	TArray<FOverlapResult> Solapes;
	Mundo->OverlapMultiByObjectType(Solapes, Propietario->GetActorLocation(), FQuat::Identity, Tipos, FCollisionShape::MakeSphere(AlcancePocion), Parametros);

	AActor* Mejor = nullptr;
	float MejorDistancia = TNumericLimits<float>::Max();
	for (const FOverlapResult& Solape : Solapes)
	{
		APawn* Pawn = Cast<APawn>(Solape.GetActor());
		if (!Pawn || Pawn == Propietario || Pawn->IsPlayerControlled())
		{
			continue;
		}
		if (ClaseEnemigo && !Pawn->IsA(ClaseEnemigo))
		{
			continue;
		}

		const float Distancia = FVector::DistSquared(Propietario->GetActorLocation(), Pawn->GetActorLocation());
		if (Distancia < MejorDistancia)
		{
			MejorDistancia = Distancia;
			Mejor = Pawn;
		}
	}
	return Mejor;
}

// NUEVO: lanza la poción al enemigo más cercano o, si no hay, al límite de alcance hacia donde mira
bool UJugadorComponent::LanzarPocion()
{
	AActor* Propietario = GetOwner();
	UWorld* Mundo = GetWorld();
	if (!EstaVivo() || !ClasePocion || !Propietario || !Mundo)
	{
		return false;
	}

	if (bHaciendoDash || EstaAtacando())
	{
		return false;
	}
	if (const ACharacter* Personaje = GetPersonaje())
	{
		if (const UCharacterMovementComponent* Movimiento = Personaje->GetCharacterMovement())
		{
			if (Movimiento->IsFalling())
			{
				return false;
			}
		}
	}

	const float Ahora = Mundo->GetTimeSeconds();
	if (Ahora - TiempoUltimaPocion < CooldownPocion)
	{
		return false;
	}

	const FVector Delante = Propietario->GetActorForwardVector();
	const FVector Origen = Propietario->GetActorLocation() + Delante * 60.f + FVector(0.f, 0.f, 50.f);

	FVector Destino;
	if (const AActor* Enemigo = BuscarEnemigoCercano())
	{
		Destino = Enemigo->GetActorLocation();
	}
	else
	{
		// Sin enemigos: al límite del alcance, pegada al suelo
		const FVector Punto = Propietario->GetActorLocation() + Delante * AlcancePocion;
		FHitResult Suelo;
		FCollisionQueryParams Parametros(SCENE_QUERY_STAT(SueloPocion), false, Propietario);
		Destino = Mundo->LineTraceSingleByChannel(Suelo, Punto + FVector(0.f, 0.f, 500.f), Punto - FVector(0.f, 0.f, 1000.f), ECC_Visibility, Parametros)
			? Suelo.ImpactPoint + FVector(0.f, 0.f, 20.f)
			: Punto;
	}

	FActorSpawnParameters Params;
	Params.Owner = Propietario;
	Params.Instigator = Cast<APawn>(Propietario);
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	APocionExplosiva* Pocion = Mundo->SpawnActor<APocionExplosiva>(ClasePocion, Origen, FRotator::ZeroRotator, Params);
	if (!Pocion)
	{
		return false;
	}

	Pocion->RadioExplosion += BonusRadioExplosion;
	Pocion->Lanzar(Destino, Propietario, ClaseEnemigo);
	Pocion->RadioHumo += BonusRadioExplosion;
	TiempoUltimaPocion = Ahora;
	OnPocionLanzada.Broadcast(Destino);
	return true;
}

void UJugadorComponent::Reaparecer(const FTransform& TransformReaparicion)
{
	ACharacter* Personaje = GetPersonaje();
	if (!Personaje || !EstaVivo())
	{
		return;
	}

	// Si caía a mitad de dash, lo corta: restaura la gravedad y avisa a la animación (OnFinDash)
	TerminarDash();
	ReiniciarCombo();
	bDashAereoUsado = false;

	// Teletransporte sin barrido y manteniendo solo la orientación horizontal
	const FRotator Rotacion(0.f, TransformReaparicion.Rotator().Yaw, 0.f);
	Personaje->SetActorLocationAndRotation(TransformReaparicion.GetLocation(), Rotacion, false, nullptr, ETeleportType::TeleportPhysics);

	// Sin esto conservaría la velocidad de caída y se hundiría al reaparecer
	if (UCharacterMovementComponent* Movimiento = Personaje->GetCharacterMovement())
	{
		Movimiento->StopMovementImmediately();
	}

	// Recoloca la cámara detrás del personaje, conservando la inclinación actual
	if (AController* Controlador = Personaje->GetController())
	{
		const FRotator Actual = Controlador->GetControlRotation();
		Controlador->SetControlRotation(FRotator(Actual.Pitch, Rotacion.Yaw, 0.f));
	}

	UE_LOG(LogTemp, Log, TEXT("El jugador reaparece en %s"), *TransformReaparicion.GetLocation().ToString());
}

void UJugadorComponent::ApplyUpgrades(int32 BonusVida, int32 BonusDanio, float BonusRadio)
{
	const int32 MaximaAnterior = VidaMaxima;

	VidaMaxima = VidaMaximaBase + BonusVida;
	Danio = DanioBase + BonusDanio;
	BonusRadioExplosion = BonusRadio;

	// La vida actual sube lo mismo que la máxima
	if (EstaVivo())
	{
		Vida = FMath::Clamp(Vida + (VidaMaxima - MaximaAnterior), 1, VidaMaxima);
	}
}