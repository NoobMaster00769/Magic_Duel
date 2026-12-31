#pragma once
#include "Engine/DataAsset.h"
#include "CometRushVfx.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class UCometRushVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Fire;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Wind;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Fireburst;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Airburst;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0",ClampMax="1"))
    float FireLead = .31f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0",ClampMax="1"))
    float WindLead = .39f;
    UPROPERTY(EditAnywhere, Category="Trail", meta=(ClampMin="0",ClampMax="150"))
    float TailOffset = 48;
    UPROPERTY(EditAnywhere, Category="Trail", meta=(ClampMin="0.05",ClampMax="2"))
    float FadeSeconds = .72f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0",ClampMax="3"))
    float FireScale = 1.16f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0",ClampMax="3"))
    float WindScale = 1.22f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0",ClampMax="260"))
    float Reach = 145;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0.02",ClampMax=".3"))
    float FollowThrough = .098f;
};
