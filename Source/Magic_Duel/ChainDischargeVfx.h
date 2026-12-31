#pragma once

#include "Engine/DataAsset.h"
#include "ChainDischargeVfx.generated.h"

// Cosmetic timing only. The two strike positions are determined by the server.
UCLASS(BlueprintType)
class UChainDischargeVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Channel", meta=(ClampMin="0.04",ClampMax="0.4"))
    float ChannelSeconds = .158f;
    UPROPERTY(EditAnywhere, Category="Channel", meta=(ClampMin="0",ClampMax="120",Units="cm"))
    float Bend = 47.f;
    UPROPERTY(EditAnywhere, Category="Forks", meta=(ClampMin="0",ClampMax="4"))
    int32 Branches = 2;
    UPROPERTY(EditAnywhere, Category="Forks", meta=(ClampMin="0.05",ClampMax="1"))
    float BranchWidth = .34f;
    UPROPERTY(EditAnywhere, Category="Forks", meta=(ClampMin="0.02",ClampMax="0.24"))
    float BranchSeconds = .084f;
    UPROPERTY(EditAnywhere, Category="Forks", meta=(ClampMin="0",ClampMax="3"))
    int32 ContactForks = 2;
    UPROPERTY(EditAnywhere, Category="Relay", meta=(ClampMin="0",ClampMax="0.25"))
    float JumpDelay = .096f;
    UPROPERTY(EditAnywhere, Category="Relay", meta=(ClampMin="0.15",ClampMax="1.5"))
    float JumpWidth = .88f;
    UPROPERTY(EditAnywhere, Category="Relay", meta=(ClampMin="0",ClampMax="2"))
    float JumpFlashScale = .92f;
    UPROPERTY(EditAnywhere, Category="Return", meta=(ClampMin="0",ClampMax="0.25"))
    float ReturnDelay = .095f;
    UPROPERTY(EditAnywhere, Category="Return", meta=(ClampMin="0",ClampMax="1"))
    float ReturnWidth = .46f;
    UPROPERTY(EditAnywhere, Category="Return", meta=(ClampMin="0.02",ClampMax="0.2"))
    float ReturnSeconds = .073f;
};
