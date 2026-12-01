// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractuableComponent.h"
#include "Interactuables.generated.h"

UENUM(BlueprintType)
enum class ETipoInteractuable : uint8
{
	Curacion   UMETA(DisplayName = "Curacion"),
	Destruible UMETA(DisplayName = "Destruible"),
	Moneda     UMETA(DisplayName = "Flores"),
	HablarNPC     UMETA(DisplayName = "HablarNPC")
};

UCLASS()
class NEKO_ADVENTURE_API AInteractuables : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AInteractuables();

	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// NUEVO: recibe el daño (ApplyDamage del ataque del jugador). Solo lo usan los Destruibles
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactuable")
	ETipoInteractuable TipoSeleccionado;

	// Oculta el actor, quita su colisión y lo marca como usado
	UFUNCTION(BlueprintCallable, Category = "Interactuable")
	void Consumir();

	// true si este tipo desaparece al usarse (Curacion, Flores y Destruible)
	UFUNCTION(BlueprintPure, Category = "Interactuable")
	bool SeConsumeAlUsar() const;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	//el que detecta cuando entra al overlap
	UFUNCTION()
	void OnOverlapBegin(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	UPROPERTY()
	UInteractuableComponent* CompActivo;

	// true cuando ya se ha consumido (evita que se ejecute dos veces)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Interactuable")
	bool bUsado = false;

private:

	//componente editable de Boxcollider (visible y legible desde Blueprint)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactuable", meta = (AllowPrivateAccess = "true"))
	class UBoxComponent* TriggerBox;

	// NUEVO: true si el actor es el jugador (tiene JugadorComponent)
	bool EsJugador(const AActor* Actor) const;

};