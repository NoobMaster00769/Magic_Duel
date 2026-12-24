#include "MageNiagaraAuthoring.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraScript.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemFactoryNew.h"

UNiagaraSystem* UMageNiagaraAuthoring::MakeSystem(const FString& PackagePath, const TArray<FString>& Templates,
	const TArray<FString>& Names, const TArray<UMaterialInterface*>& Materials)
{
	if (Templates.Num() != Names.Num() || Templates.Num() != Materials.Num()) { return nullptr; }
	const FString Name = FPackageName::GetLongPackageAssetName(PackagePath);
	if (UNiagaraSystem* Existing = LoadObject<UNiagaraSystem>(nullptr, *(PackagePath + TEXT(".") + Name)))
	{
		return Existing;
	}
	TArray<UNiagaraEmitter*> Sources;
	for (const FString& Template : Templates)
	{
		UNiagaraEmitter* Emitter = LoadObject<UNiagaraEmitter>(nullptr, *Template);
		if (!Emitter) { return nullptr; }
		Sources.Add(Emitter);
	}
	UPackage* Package = CreatePackage(*PackagePath);
	UNiagaraSystem* System = NewObject<UNiagaraSystem>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
	UNiagaraSystemFactoryNew::InitializeSystem(System, true);
	for (int32 Index = 0; Index < Sources.Num(); ++Index)
	{
		UNiagaraEmitter& Source = *Sources[Index];
		const FGuid Id = FNiagaraEditorUtilities::AddEmitterToSystem(*System, Source, Source.GetExposedVersion().VersionGuid, true);
		for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			if (Handle.GetId() != Id) { continue; }
			Handle.SetName(FName(*Names[Index]), *System);
			for (UNiagaraRendererProperties* Renderer : Handle.GetEmitterData()->GetRenderers())
			{
				if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
				{
					Sprite->Material = Materials[Index];
				}
			}
		}
	}
	FAssetRegistryModule::AssetCreated(System);
	CompileSystem(System);
	System->MarkPackageDirty();
	return System;
}

FString UMageNiagaraAuthoring::TuneLayer(UNiagaraSystem* System, int32 Index, const TMap<FString, FString>& Values,
	bool bLocalSpace, bool bVelocityAligned)
{
	if (!System || !System->GetEmitterHandles().IsValidIndex(Index)) { return TEXT("Invalid layer"); }
	FVersionedNiagaraEmitterData* Data = System->GetEmitterHandles()[Index].GetEmitterData();
	Data->bLocalSpace = bLocalSpace;
	for (UNiagaraRendererProperties* Renderer : Data->GetRenderers())
	{
		if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
		{
			Sprite->Alignment = bVelocityAligned ? ENiagaraSpriteAlignment::VelocityAligned : ENiagaraSpriteAlignment::Unaligned;
		}
	}
	TArray<UNiagaraScript*> Scripts;
	Data->GetScripts(Scripts, false, false);
	TSet<FString> Matched;
	for (UNiagaraScript* Script : Scripts)
	{
		TArray<FNiagaraVariable> Parameters;
		Script->RapidIterationParameters.GetParameters(Parameters);
		for (const FNiagaraVariable& Parameter : Parameters)
		{
			for (const auto& Pair : Values)
			{
				if (!Parameter.GetName().ToString().EndsWith(TEXT(".") + Pair.Key)) { continue; }
				const FNiagaraTypeDefinition& Type = Parameter.GetType();
				TArray<FString> Parts;
				Pair.Value.ParseIntoArray(Parts, TEXT(","));
				bool bSet = false;
				if (Type == FNiagaraTypeDefinition::GetFloatDef() && Parts.Num() == 1)
				{
					bSet = Script->RapidIterationParameters.SetParameterValue(FCString::Atof(*Parts[0]), Parameter);
				}
				else if (Type == FNiagaraTypeDefinition::GetIntDef() && Parts.Num() == 1)
				{
					bSet = Script->RapidIterationParameters.SetParameterValue(FCString::Atoi(*Parts[0]), Parameter);
				}
				else if (Type == FNiagaraTypeDefinition::GetVec2Def() && Parts.Num() == 2)
				{
					bSet = Script->RapidIterationParameters.SetParameterValue(FVector2f(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1])), Parameter);
				}
				else if (Type == FNiagaraTypeDefinition::GetVec3Def() && Parts.Num() == 3)
				{
					bSet = Script->RapidIterationParameters.SetParameterValue(FVector3f(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])), Parameter);
				}
				if (bSet) { Matched.Add(Pair.Key); }
			}
		}
	}
	System->MarkPackageDirty();
	FString Report;
	for (const auto& Pair : Values) { if (!Matched.Contains(Pair.Key)) { Report += TEXT("UNMATCHED: ") + Pair.Key + TEXT("\n"); } }
	return Report;
}

bool UMageNiagaraAuthoring::CompileSystem(UNiagaraSystem* System)
{
	if (!System) { return false; }
	System->RequestCompile(true);
	System->WaitForCompilationComplete(false, false);
	System->MarkPackageDirty();
	return System->IsValid() && System->IsReadyToRun();
}

FString UMageNiagaraAuthoring::PolishTempest(UNiagaraSystem* System, float BodyDensity, float BodyWidth,
                                            float Brightness, float BeamWidth)
{
	if (!System || !System->GetPathName().StartsWith(TEXT("/Game/MyVFX/Tempest/")))
		return TEXT("Invalid Tempest system");
	const bool bBody = System->GetName() == TEXT("NS_BodyLightning");
	FString Report;
	System->Modify();
	for (auto& Handle : System->GetEmitterHandles())
	{
		auto* Data = Handle.GetEmitterData();
		if (!Data)
			continue;
		TArray<UNiagaraScript*> Scripts;
		Data->GetScripts(Scripts, false, false);
		TSet<UNiagaraScript*> Seen;
		for (auto* Script : Scripts)
		{
			if (!Script || Seen.Contains(Script))
				continue;
			Seen.Add(Script);
			auto& Store = Script->RapidIterationParameters;
			TArray<FNiagaraVariable> Parameters;
			Store.GetParameters(Parameters);
			for (const auto& Parameter : Parameters)
			{
				const FString Name = Parameter.GetName().ToString();
				float Factor = 1.f;
				if (bBody && (Name.EndsWith(TEXT(".Spawn Count")) || Name.EndsWith(TEXT(".SpawnRate.SpawnRate"))))
					Factor = BodyDensity;
				else if (bBody && (Name.EndsWith(TEXT(".Particle Scale")) || Name.EndsWith(TEXT(".Max Particle Size"))))
					Factor = BodyWidth;
				else if (!bBody && Name.EndsWith(TEXT(".Beam Width")))
					Factor = BeamWidth;
				else if (Name.EndsWith(TEXT(".Scale RGB")) && (bBody || Handle.GetName().ToString().StartsWith(TEXT("LightningStrike"))))
					Factor = Brightness;
				if (Factor == 1.f)
					continue;
				Script->Modify();
				if (Parameter.GetType() == FNiagaraTypeDefinition::GetFloatDef())
				{
					const float Old = Store.GetParameterValue<float>(Parameter);
					Store.SetParameterValue(Old * Factor, Parameter);
					Report += FString::Printf(TEXT("%s %.3f -> %.3f\n"), *Name, Old, Old * Factor);
				}
				else if (Parameter.GetType() == FNiagaraTypeDefinition::GetIntDef())
				{
					const int32 Old = Store.GetParameterValue<int32>(Parameter);
					const int32 New = FMath::RoundToInt(Old * Factor);
					Store.SetParameterValue(New, Parameter);
					Report += FString::Printf(TEXT("%s %d -> %d\n"), *Name, Old, New);
				}
				else if (Parameter.GetType() == FNiagaraTypeDefinition::GetVec3Def())
				{
					const FVector3f Old = Store.GetParameterValue<FVector3f>(Parameter);
					const FVector3f New = Old * Factor;
					Store.SetParameterValue(New, Parameter);
					Report += FString::Printf(TEXT("%s %s -> %s\n"), *Name, *Old.ToString(), *New.ToString());
				}
			}
		}
	}
	System->MarkPackageDirty();
	return Report;
}
#else
UNiagaraSystem* UMageNiagaraAuthoring::MakeSystem(const FString&, const TArray<FString>&, const TArray<FString>&, const TArray<UMaterialInterface*>&) { return nullptr; }
FString UMageNiagaraAuthoring::TuneLayer(UNiagaraSystem*, int32, const TMap<FString, FString>&, bool, bool) { return FString(); }
bool UMageNiagaraAuthoring::CompileSystem(UNiagaraSystem*) { return false; }
#endif
