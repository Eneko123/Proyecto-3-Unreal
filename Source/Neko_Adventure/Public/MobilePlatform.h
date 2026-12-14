// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MobilePlatform.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class USplineComponent;
class USceneComponent;

UCLASS()
class NEKO_ADVENTURE_API AMobilePlatform : public AActor
{
	GENERATED_BODY()
	
public:
	AMobilePlatform();
	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

	// ---------- Componentes ----------
	UPROPERTY(VisibleAnywhere, Category = "Plataforma|Componentes")
	USceneComponent* Raiz;

	UPROPERTY(VisibleAnywhere, Category = "Plataforma|Componentes")
	UStaticMeshComponent* Malla;

	UPROPERTY(VisibleAnywhere, Category = "Plataforma|Componentes")
	UBoxComponent* Trigger;

	UPROPERTY(VisibleAnywhere, Category = "Plataforma|Componentes")
	USplineComponent* Ruta;

	// ---------- Movimiento ----------
	UPROPERTY(EditAnywhere, Category = "Plataforma|Movimiento")
	bool bMover = true;

	UPROPERTY(EditAnywhere, Category = "Plataforma|Movimiento", meta = (EditCondition = "bMover"))
	bool bUsarSpline = false;

	/** Punto final del recorrido lineal, relativo al actor (se edita con el widget 3D). */
	UPROPERTY(EditAnywhere, Category = "Plataforma|Movimiento",
		meta = (MakeEditWidget = true, EditCondition = "bMover && !bUsarSpline", EditConditionHides))
	FVector Destino = FVector(0.f, 0.f, 300.f);

	/** Velocidad en unidades de Unreal por segundo. */
	UPROPERTY(EditAnywhere, Category = "Plataforma|Movimiento", meta = (EditCondition = "bMover", ClampMin = "1.0"))
	float Velocidad = 150.f;

	// ---------- Pausa ----------
	UPROPERTY(EditAnywhere, Category = "Plataforma|Pausa", meta = (EditCondition = "bMover"))
	bool bPausaEnExtremos = false;

	UPROPERTY(EditAnywhere, Category = "Plataforma|Pausa",
		meta = (EditCondition = "bMover && bPausaEnExtremos", EditConditionHides, ClampMin = "0.0"))
	float TiempoPausa = 1.5f;

	// ---------- Activación ----------
	/** Si está activo, la plataforma espera a que un personaje la pise para empezar. */
	UPROPERTY(EditAnywhere, Category = "Plataforma|Activacion")
	bool bActivarAlPisar = false;

	// ---------- Rotación ----------
	UPROPERTY(EditAnywhere, Category = "Plataforma|Rotacion")
	bool bRotar = false;

	/** Grados por segundo en cada eje (Pitch, Yaw, Roll). */
	UPROPERTY(EditAnywhere, Category = "Plataforma|Rotacion",
		meta = (EditCondition = "bRotar", EditConditionHides))
	FRotator VelocidadRotacion = FRotator(0.f, 45.f, 0.f);

private:
	UFUNCTION()
	void AlEmpezarOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void Activar();
	void ActualizarDesplazamiento(float DeltaTime);
	void ActualizarRotacion(float DeltaTime);
	void AplicarPosicion();

	// Estado interno
	bool bActiva = true;
	bool bPuedeMoverse = false;
	bool bBucle = false;

	FVector PosicionInicialLocal = FVector::ZeroVector;
	float Longitud = 0.f;         // longitud total del recorrido
	float DistanciaActual = 0.f;  // posición dentro del recorrido [0, Longitud]
	float Sentido = 1.f;          // +1 ida, -1 vuelta
	float PausaRestante = 0.f;
};
