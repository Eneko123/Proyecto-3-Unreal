// PocionExplosiva.h
// Poción arrojadiza: vuela en arco, explota al chocar (daño en área) y deja humo que hace daño por ticks.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/TimerHandle.h"
#include "PocionExplosiva.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

UCLASS(Blueprintable)
class NEKO_ADVENTURE_API APocionExplosiva : public AActor
{
	GENERATED_BODY()

public:
	APocionExplosiva();

	// La lanza hacia Destino describiendo un arco. Lanzador = el jugador. ClaseEnemigo (opcional) filtra a quién daña.
	UFUNCTION(BlueprintCallable, Category = "Pocion")
	void Lanzar(const FVector& Destino, AActor* Lanzador, TSubclassOf<AActor> ClaseEnemigoFiltro);

	// ---------- Componentes ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocion|Componentes")
	TObjectPtr<USphereComponent> Colision;

	// Pon aquí el mesh del frasco desde el Blueprint hijo
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocion|Componentes")
	TObjectPtr<UStaticMeshComponent> Malla;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocion|Componentes")
	TObjectPtr<UProjectileMovementComponent> Movimiento;

	// ---------- Vuelo ----------

	// Segundos que tarda en llegar al destino (menos = tiro más tenso y rápido)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocion|Vuelo", meta = (ClampMin = "0.1", Units = "s"))
	float TiempoVuelo = 0.6f;

	// ---------- Explosión ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocion|Explosion", meta = (ClampMin = "0.0"))
	float DanioExplosion = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocion|Explosion", meta = (ClampMin = "0.0", Units = "cm"))
	float RadioExplosion = 300.f;

	// ---------- Humo ----------

	// Daño de cada "tick" del humo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocion|Humo", meta = (ClampMin = "0.0"))
	float DanioHumo = 5.f;

	// Cada cuántos segundos hace daño el humo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocion|Humo", meta = (ClampMin = "0.05", Units = "s"))
	float IntervaloHumo = 0.5f;

	// Cuántos segundos permanece el humo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocion|Humo", meta = (ClampMin = "0.0", Units = "s"))
	float DuracionHumo = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocion|Humo", meta = (ClampMin = "0.0", Units = "cm"))
	float RadioHumo = 250.f;

	// ---------- Debug ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocion|Debug")
	bool bMostrarZonas = false;

	// ---------- Eventos para el Blueprint hijo (partículas, sonido...) ----------

	// Al explotar: aquí pon la explosión (Niagara, sonido...)
	UFUNCTION(BlueprintImplementableEvent, Category = "Pocion|Eventos")
	void AlExplotar(const FVector& Lugar);

	// Cuando empieza el humo: aquí crea el Niagara del humo
	UFUNCTION(BlueprintImplementableEvent, Category = "Pocion|Eventos")
	void AlEmpezarHumo(const FVector& Lugar);

	// Cuando acaba el humo (justo antes de destruirse la poción): aquí desactiva el humo
	UFUNCTION(BlueprintImplementableEvent, Category = "Pocion|Eventos")
	void AlTerminarHumo();

protected:
	virtual void BeginPlay() override;

private:
	// Lo llama el ProjectileMovement cuando choca con algo
	UFUNCTION()
	void AlPararProyectil(const FHitResult& Impacto);

	void Explotar();
	void DanioDeHumo();
	void TerminarHumo();

	// Daña a lo que haya en una esfera. bIncluirObjetos = también cajas destruibles (solo en la explosión)
	void DanarZona(float Radio, float Cantidad, bool bIncluirObjetos);
	bool EsObjetivoValido(const AActor* Actor) const;

	bool bExplotada = false;

	TSubclassOf<AActor> ClaseEnemigo;

	FTimerHandle TimerHumo;
	FTimerHandle TimerFinHumo;
	FTimerHandle TimerSeguridad;
};