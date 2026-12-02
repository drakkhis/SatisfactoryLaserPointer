#include "LaserPointerBuildVFXCommandlet.h"

#include "Algo/Reverse.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_Niagara.h"
#include "Materials/Material.h"
#include "Misc/PackageName.h"
#include "NiagaraCommon.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeAssignment.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraParameterMapHistory.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraScript.h"
#include "NiagaraScriptSource.h"
#include "NiagaraScriptVariable.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemFactoryNew.h"
#include "NiagaraTypes.h"
#include "UpgradeNiagaraScriptResults.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "ViewModels/Stack/NiagaraParameterHandle.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"

DEFINE_LOG_CATEGORY_STATIC(LogLaserPointerVFXBuilder, Log, All);

namespace
{
constexpr const TCHAR* kBeamMaterialPath = TEXT("/LaserPointer/VFX/M_LaserBeam.M_LaserBeam");
constexpr const TCHAR* kDotMaterialPath = TEXT("/LaserPointer/VFX/M_LaserDot.M_LaserDot");
constexpr const TCHAR* kSystemPackageName = TEXT("/LaserPointer/VFX/NS_LaserBeam");
constexpr const TCHAR* kDynamicBeamTemplatePath = TEXT("/Niagara/DefaultAssets/Templates/Emitters/DynamicBeam.DynamicBeam");
constexpr const TCHAR* kSimpleSpriteBurstTemplatePath = TEXT("/Niagara/DefaultAssets/Templates/Emitters/SimpleSpriteBurst.SimpleSpriteBurst");

constexpr const TCHAR* kDynDistBetweenPositions = TEXT("/Niagara/DynamicInputs/Vectors/Position/DistanceBetweenPositions.DistanceBetweenPositions");
constexpr const TCHAR* kDynMultiplyFloat = TEXT("/Niagara/DynamicInputs/Multiply/Multiply_Float.Multiply_Float");
constexpr const TCHAR* kDynClampFloat = TEXT("/Niagara/DynamicInputs/Clamp/ClampFloat.ClampFloat");
constexpr const TCHAR* kDynVector2DFromFloat = TEXT("/Niagara/DynamicInputs/TypeConversions/Vector2DFromFloat.Vector2DFromFloat");
constexpr const TCHAR* kDynCustomColorFromBool = TEXT("/Niagara/DynamicInputs/TypeConversions/MakeCustomLinearColorFromBool.MakeCustomLinearColorFromBool");
constexpr const TCHAR* kDynConvertPositionToVector = TEXT("/Niagara/DynamicInputs/Transforms/ConvertPositionToVector.ConvertPositionToVector");

UEdGraphPin* FindParameterMapInputPin(UEdGraphNode* Node)
{
	if (Node == nullptr)
	{
		return nullptr;
	}
	for (UEdGraphPin* Pin : Node->Pins)
	{
		if (Pin != nullptr
			&& Pin->Direction == EGPD_Input
			&& Pin->PinType.PinSubCategoryObject == FNiagaraTypeDefinition::GetParameterMapStruct())
		{
			return Pin;
		}
	}
	return nullptr;
}

void CollectStackModules(UNiagaraNodeOutput* OutputNode, TArray<UNiagaraNodeFunctionCall*>& OutModules)
{
	OutModules.Reset();
	if (OutputNode == nullptr)
	{
		return;
	}

	TSet<UEdGraphNode*> Visited;
	UEdGraphNode* Cursor = OutputNode;
	while (Cursor != nullptr && !Visited.Contains(Cursor))
	{
		Visited.Add(Cursor);
		if (Cursor != OutputNode)
		{
			if (UNiagaraNodeFunctionCall* FuncNode = Cast<UNiagaraNodeFunctionCall>(Cursor))
			{
				OutModules.Add(FuncNode);
			}
		}

		UEdGraphPin* MapIn = FindParameterMapInputPin(Cursor);
		if (MapIn != nullptr && MapIn->LinkedTo.Num() > 0 && MapIn->LinkedTo[0] != nullptr)
		{
			Cursor = MapIn->LinkedTo[0]->GetOwningNode();
		}
		else
		{
			Cursor = nullptr;
		}
	}

	Algo::Reverse(OutModules);
}

UNiagaraNodeFunctionCall* FindModuleByNameContains(const TArray<UNiagaraNodeFunctionCall*>& Modules, const FString& Substring)
{
	for (UNiagaraNodeFunctionCall* Module : Modules)
	{
		if (Module == nullptr)
		{
			continue;
		}
		const FString FuncName = Module->GetFunctionName();
		const FString ScriptName = Module->FunctionScript ? Module->FunctionScript->GetName() : FString();
		if (FuncName.Contains(Substring, ESearchCase::IgnoreCase) || ScriptName.Contains(Substring, ESearchCase::IgnoreCase))
		{
			return Module;
		}
	}
	return nullptr;
}

bool FindStackInputByName(
	const UNiagaraNodeFunctionCall& Node,
	const FCompileConstantResolver& Resolver,
	const FString& TargetName,
	FNiagaraVariable& OutInput)
{
	TArray<FNiagaraVariable> Inputs;
	FNiagaraStackGraphUtilities::GetStackFunctionInputs(
		Node,
		Inputs,
		Resolver,
		FNiagaraStackGraphUtilities::ENiagaraGetStackFunctionInputPinsOptions::ModuleInputsOnly,
		false);

	for (const FNiagaraVariable& Var : Inputs)
	{
		const FString VarName = Var.GetName().ToString();
		FString Stripped = VarName;
		int32 DotIdx = INDEX_NONE;
		if (Stripped.FindLastChar(TEXT('.'), DotIdx))
		{
			Stripped = Stripped.Mid(DotIdx + 1);
		}
		if (VarName.Equals(TargetName, ESearchCase::IgnoreCase)
			|| Stripped.Equals(TargetName, ESearchCase::IgnoreCase))
		{
			OutInput = Var;
			return true;
		}
	}

	UE_LOG(LogLaserPointerVFXBuilder, Warning, TEXT("Input '%s' not found on '%s'. Available inputs:"), *TargetName, *Node.GetFunctionName());
	for (const FNiagaraVariable& Var : Inputs)
	{
		UE_LOG(LogLaserPointerVFXBuilder, Warning, TEXT("  - %s (%s)"), *Var.GetName().ToString(), *Var.GetType().GetName());
	}
	return false;
}

UEdGraphPin* FindExistingOverridePinOnOverrideNode(UNiagaraNodeFunctionCall& Node, const FNiagaraParameterHandle& AliasedHandle)
{
	UEdGraphPin* MapIn = FindParameterMapInputPin(&Node);
	if (MapIn == nullptr || MapIn->LinkedTo.Num() == 0 || MapIn->LinkedTo[0] == nullptr)
	{
		return nullptr;
	}
	UEdGraphNode* PrevNode = MapIn->LinkedTo[0]->GetOwningNode();
	if (PrevNode == nullptr)
	{
		return nullptr;
	}
	const FName TargetPinName = AliasedHandle.GetParameterHandleString();
	for (UEdGraphPin* Pin : PrevNode->Pins)
	{
		if (Pin != nullptr && Pin->Direction == EGPD_Input && Pin->PinName == TargetPinName)
		{
			return Pin;
		}
	}
	return nullptr;
}

UEdGraphPin& PrepareFreshOverridePin(
	UNiagaraNodeFunctionCall& Node,
	UNiagaraGraph* Graph,
	const FNiagaraVariable& InputVar)
{
	const FNiagaraParameterHandle AliasedHandle = FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(
		FNiagaraParameterHandle(InputVar.GetName()),
		&Node);

	FGuid VarGuid;
	if (Graph != nullptr)
	{
		if (TOptional<FNiagaraVariableMetaData> Meta = Graph->GetMetaData(InputVar); Meta.IsSet())
		{
			VarGuid = Meta->GetVariableGuid();
		}
	}

	UEdGraphPin& OverridePin = FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(
		Node,
		AliasedHandle,
		InputVar.GetType(),
		VarGuid,
		FGuid());
	OverridePin.BreakAllPinLinks(true);
	return OverridePin;
}

void CollectAffectedScripts(
	UNiagaraSystem& System,
	FVersionedNiagaraEmitterData& EmitterData,
	ENiagaraScriptUsage ModuleUsage,
	TArray<UNiagaraScript*>& OutScripts)
{
	OutScripts.Reset();
	auto AddIfValid = [&OutScripts](UNiagaraScript* Script)
	{
		if (IsValid(Script))
		{
			OutScripts.AddUnique(Script);
		}
	};

	AddIfValid(System.GetSystemSpawnScript());
	AddIfValid(System.GetSystemUpdateScript());
	switch (ModuleUsage)
	{
	case ENiagaraScriptUsage::EmitterSpawnScript:
		AddIfValid(EmitterData.EmitterSpawnScriptProps.Script);
		break;
	case ENiagaraScriptUsage::EmitterUpdateScript:
		AddIfValid(EmitterData.EmitterUpdateScriptProps.Script);
		break;
	case ENiagaraScriptUsage::ParticleSpawnScript:
		AddIfValid(EmitterData.SpawnScriptProps.Script);
		break;
	case ENiagaraScriptUsage::ParticleUpdateScript:
		AddIfValid(EmitterData.UpdateScriptProps.Script);
		break;
	default:
		break;
	}
}

void RemoveRapidIterationParamFromScripts(
	UNiagaraNodeFunctionCall& Node,
	const FNiagaraVariable& InputVar,
	const FString& UniqueEmitterName,
	ENiagaraScriptUsage ModuleUsage,
	TArrayView<UNiagaraScript*> AffectedScripts)
{
	const FNiagaraParameterHandle AliasedHandle = FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(
		FNiagaraParameterHandle(InputVar.GetName()),
		&Node);

	const FNiagaraVariable ExactRapidVar = FNiagaraUtilities::ConvertVariableToRapidIterationConstantName(
		FNiagaraVariable(InputVar.GetType(), AliasedHandle.GetParameterHandleString()),
		*UniqueEmitterName,
		ModuleUsage);

	const FString EmitterPrefix = FString::Printf(TEXT("Constants.%s."), *UniqueEmitterName);
	const FString AliasedSuffix = FString(TEXT(".")) + AliasedHandle.GetParameterHandleString().ToString();

	for (UNiagaraScript* Script : AffectedScripts)
	{
		if (!IsValid(Script))
		{
			continue;
		}

		bool bRemoved = Script->RapidIterationParameters.RemoveParameter(ExactRapidVar);

		TArray<FNiagaraVariable> ExistingParams;
		Script->RapidIterationParameters.GetParameters(ExistingParams);
		for (const FNiagaraVariable& Existing : ExistingParams)
		{
			const FString ExistingName = Existing.GetName().ToString();
			const bool bMatchesEmitterOrTemplate = ExistingName.StartsWith(EmitterPrefix)
				|| ExistingName.StartsWith(TEXT("Constants.DynamicBeam."))
				|| ExistingName.StartsWith(TEXT("Constants.SimpleSpriteBurst."));
			if (bMatchesEmitterOrTemplate && ExistingName.EndsWith(AliasedSuffix))
			{
				bRemoved |= Script->RapidIterationParameters.RemoveParameter(Existing);
			}
		}

		if (bRemoved)
		{
			Script->Modify();
			UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("Removed stale rapid-iteration param '%s' from '%s'."),
				*ExactRapidVar.GetName().ToString(), *Script->GetName());
		}
	}
}

bool LinkInputToUserParam(
	UNiagaraNodeFunctionCall& Node,
	UNiagaraGraph* Graph,
	const FCompileConstantResolver& Resolver,
	const FString& UniqueEmitterName,
	ENiagaraScriptUsage ModuleUsage,
	TArrayView<UNiagaraScript*> AffectedScripts,
	const FString& InputName,
	const FNiagaraVariableBase& UserParam,
	const TSet<FNiagaraVariableBase>& KnownParams)
{
	FNiagaraVariable InputVar;
	if (!FindStackInputByName(Node, Resolver, InputName, InputVar))
	{
		return false;
	}

	RemoveRapidIterationParamFromScripts(Node, InputVar, UniqueEmitterName, ModuleUsage, AffectedScripts);

	UEdGraphPin& OverridePin = PrepareFreshOverridePin(Node, Graph, InputVar);
	FNiagaraStackGraphUtilities::SetLinkedParameterValueForFunctionInput(
		OverridePin,
		UserParam,
		KnownParams,
		ENiagaraDefaultMode::FailIfPreviouslyNotSet);
	return true;
}

bool SetInputDynamicScript(
	UNiagaraNodeFunctionCall& Node,
	UNiagaraGraph* Graph,
	const FCompileConstantResolver& Resolver,
	const FString& UniqueEmitterName,
	ENiagaraScriptUsage ModuleUsage,
	TArrayView<UNiagaraScript*> AffectedScripts,
	const FString& InputName,
	const TCHAR* DynamicScriptAssetPath,
	UNiagaraNodeFunctionCall*& OutDynamicNode)
{
	FNiagaraVariable InputVar;
	if (!FindStackInputByName(Node, Resolver, InputName, InputVar))
	{
		return false;
	}

	UNiagaraScript* DynScript = LoadObject<UNiagaraScript>(nullptr, DynamicScriptAssetPath);
	if (!IsValid(DynScript))
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to load dynamic input script: %s"), DynamicScriptAssetPath);
		return false;
	}

	RemoveRapidIterationParamFromScripts(Node, InputVar, UniqueEmitterName, ModuleUsage, AffectedScripts);

	UEdGraphPin& OverridePin = PrepareFreshOverridePin(Node, Graph, InputVar);
	FNiagaraStackGraphUtilities::SetDynamicInputForFunctionInput(OverridePin, DynScript, OutDynamicNode);
	return IsValid(OutDynamicNode);
}

template <typename TValue>
bool SetInputRapidIterationValue(
	UNiagaraNodeFunctionCall& Node,
	const FCompileConstantResolver& Resolver,
	const FString& UniqueEmitterName,
	ENiagaraScriptUsage ModuleUsage,
	TArrayView<UNiagaraScript*> AffectedScripts,
	const FString& InputName,
	const TValue& Value)
{
	FNiagaraVariable InputVar;
	if (!FindStackInputByName(Node, Resolver, InputName, InputVar))
	{
		return false;
	}

	const FNiagaraParameterHandle AliasedHandle = FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(
		FNiagaraParameterHandle(InputVar.GetName()),
		&Node);

	if (UEdGraphPin* ExistingOverridePin = FindExistingOverridePinOnOverrideNode(Node, AliasedHandle))
	{
		ExistingOverridePin->BreakAllPinLinks(true);
		if (UEdGraphNode* OverrideNode = ExistingOverridePin->GetOwningNode())
		{
			OverrideNode->Modify();
			OverrideNode->RemovePin(ExistingOverridePin);
		}
	}

	FNiagaraVariable RapidVar = FNiagaraUtilities::ConvertVariableToRapidIterationConstantName(
		FNiagaraVariable(InputVar.GetType(), AliasedHandle.GetParameterHandleString()),
		*UniqueEmitterName,
		ModuleUsage);
	RapidVar.SetValue(Value);

	bool bWroteAny = false;
	for (UNiagaraScript* Script : AffectedScripts)
	{
		if (IsValid(Script))
		{
			Script->Modify();
			Script->RapidIterationParameters.SetParameterData(RapidVar.GetData(), RapidVar, /*bAddParameterIfMissing=*/true);
			bWroteAny = true;
		}
	}
	return bWroteAny;
}

bool SetStaticSwitchPinValue(
	UNiagaraNodeFunctionCall& Node,
	FCompileConstantResolver& Resolver,
	const FString& PinNameSubstring,
	const FString& NewDefaultValue)
{
	TArray<UEdGraphPin*> StaticPins;
	TSet<UEdGraphPin*> HiddenPins;
	FNiagaraStackGraphUtilities::GetStackFunctionStaticSwitchPins(Node, StaticPins, HiddenPins, Resolver);
	for (UEdGraphPin* Pin : StaticPins)
	{
		if (Pin != nullptr && Pin->PinName.ToString().Contains(PinNameSubstring, ESearchCase::IgnoreCase))
		{
			Pin->Modify();
			Pin->DefaultValue = NewDefaultValue;
			Node.MarkNodeRequiresSynchronization(TEXT("StaticSwitchChanged"), true);
			return true;
		}
	}
	UE_LOG(LogLaserPointerVFXBuilder, Warning, TEXT("Static switch pin containing '%s' not found on '%s'"), *PinNameSubstring, *Node.GetFunctionName());
	return false;
}

void FinalizeGraphEdits(UNiagaraGraph* Graph)
{
	if (Graph == nullptr)
	{
		return;
	}
	const ENiagaraScriptUsage Usages[] = {
		ENiagaraScriptUsage::EmitterUpdateScript,
		ENiagaraScriptUsage::ParticleSpawnScript,
		ENiagaraScriptUsage::ParticleUpdateScript
	};
	for (ENiagaraScriptUsage Usage : Usages)
	{
		if (UNiagaraNodeOutput* Out = Graph->FindEquivalentOutputNode(Usage))
		{
			Out->MarkNodeRequiresSynchronization(TEXT("EmitterGraphEdited"), true);
		}
	}
	Graph->ConditionalRefreshParameterReferences();
	Graph->NotifyGraphChanged();
}

void UpgradeModuleToExposedVersion(UNiagaraNodeFunctionCall& Node, const FCompileConstantResolver& Resolver)
{
	if (!IsValid(Node.FunctionScript) || !Node.FunctionScript->IsVersioningEnabled())
	{
		return;
	}
	const FGuid ExposedGuid = Node.FunctionScript->GetExposedVersion().VersionGuid;
	UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("%s SelectedVersion=%s ExposedVersion=%s"),
		*Node.GetFunctionName(), *Node.SelectedScriptVersion.ToString(), *ExposedGuid.ToString());
	if (ExposedGuid.IsValid() && Node.SelectedScriptVersion != ExposedGuid)
	{
		FNiagaraScriptVersionUpgradeContext UpgradeContext;
		UpgradeContext.bSkipPythonScript = true;
		UpgradeContext.ConstantResolver = Resolver;
		Node.ChangeScriptVersion(ExposedGuid, UpgradeContext, false, false);
		Node.RefreshFromExternalChanges();
		UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("Upgraded %s to ExposedVersion=%s"),
			*Node.GetFunctionName(), *ExposedGuid.ToString());
	}
}

void DumpEmitterStack(const FNiagaraEmitterHandle& Handle, const FVersionedNiagaraEmitterData* Data, UNiagaraGraph* Graph)
{
	if (Data == nullptr || Graph == nullptr)
	{
		return;
	}

	const ENiagaraScriptUsage Usages[] = {
		ENiagaraScriptUsage::EmitterSpawnScript,
		ENiagaraScriptUsage::EmitterUpdateScript,
		ENiagaraScriptUsage::ParticleSpawnScript,
		ENiagaraScriptUsage::ParticleUpdateScript
	};

	for (ENiagaraScriptUsage Usage : Usages)
	{
		UNiagaraNodeOutput* OutputNode = Graph->FindEquivalentOutputNode(Usage);
		if (OutputNode == nullptr)
		{
			continue;
		}
		TArray<UNiagaraNodeFunctionCall*> Modules;
		CollectStackModules(OutputNode, Modules);
		FCompileConstantResolver Resolver(Handle.GetInstance(), Usage);
		UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("[%s] Usage=%d Modules=%d"), *Handle.GetName().ToString(), static_cast<int32>(Usage), Modules.Num());
		for (UNiagaraNodeFunctionCall* Mod : Modules)
		{
			TArray<FNiagaraVariable> Inputs;
			FNiagaraStackGraphUtilities::GetStackFunctionInputs(*Mod, Inputs, Resolver, FNiagaraStackGraphUtilities::ENiagaraGetStackFunctionInputPinsOptions::ModuleInputsOnly, false);
			FString InputList;
			for (const FNiagaraVariable& Var : Inputs)
			{
				InputList += FString::Printf(TEXT("%s(%s), "), *Var.GetName().ToString(), *Var.GetType().GetName());
			}
			TArray<UEdGraphPin*> SwitchPins;
			TSet<UEdGraphPin*> HiddenPins;
			FNiagaraStackGraphUtilities::GetStackFunctionStaticSwitchPins(*Mod, SwitchPins, HiddenPins, Resolver);
			FString SwitchList;
			for (UEdGraphPin* Pin : SwitchPins)
			{
				if (Pin != nullptr)
				{
					SwitchList += FString::Printf(TEXT("%s=%s, "), *Pin->PinName.ToString(), *Pin->DefaultValue);
				}
			}
			UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("  Module: %s | Switches: [%s] | Inputs: %s"), *Mod->GetFunctionName(), *SwitchList, *InputList);
		}
	}
}

bool CheckScriptCompilation(const FString& Label, const UNiagaraScript* Script)
{
	if (!IsValid(Script))
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Null script during compile check: %s"), *Label);
		return false;
	}

	const ENiagaraScriptCompileStatus Status = Script->GetLastCompileStatus();
	const FNiagaraVMExecutableData& VMData = Script->GetVMExecutableData();
	for (const FNiagaraCompileEvent& Event : VMData.LastCompileEvents)
	{
		if (Event.Severity == FNiagaraCompileEventSeverity::Error)
		{
			UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("[%s] Compile Error: %s"), *Label, *Event.Message);
		}
		else if (Event.Severity == FNiagaraCompileEventSeverity::Warning)
		{
			UE_LOG(LogLaserPointerVFXBuilder, Warning, TEXT("[%s] Compile Warning: %s"), *Label, *Event.Message);
		}
	}

	if (!VMData.ErrorMsg.IsEmpty())
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("[%s] VM ErrorMsg: %s"), *Label, *VMData.ErrorMsg);
	}

	const bool bOk = (Status == ENiagaraScriptCompileStatus::NCS_UpToDate || Status == ENiagaraScriptCompileStatus::NCS_UpToDateWithWarnings);
	UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("[%s] Compile status = %d (%s)"), *Label, static_cast<int32>(Status), bOk ? TEXT("OK") : TEXT("FAIL"));
	return bOk;
}
} // namespace

ULaserPointerBuildVFXCommandlet::ULaserPointerBuildVFXCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 ULaserPointerBuildVFXCommandlet::Main(const FString& Params)
{
	(void)Params;
	UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("Starting LaserPointerBuildVFX commandlet..."));

	UMaterial* BeamMat = LoadObject<UMaterial>(nullptr, kBeamMaterialPath);
	UMaterial* DotMat = LoadObject<UMaterial>(nullptr, kDotMaterialPath);
	if (!IsValid(BeamMat) || !IsValid(DotMat))
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Missing M_LaserBeam (%p) or M_LaserDot (%p). Run generate_vfx_assets.py first."), BeamMat, DotMat);
		return 1;
	}

	BeamMat->SetShadingModel(MSM_Unlit);
	BeamMat->BlendMode = BLEND_Additive;
	BeamMat->TwoSided = true;
	BeamMat->bUsedWithNiagaraRibbons = true;
	DotMat->SetShadingModel(MSM_Unlit);
	DotMat->BlendMode = BLEND_Additive;
	DotMat->TwoSided = true;
	DotMat->bUsedWithNiagaraSprites = true;

	UNiagaraEmitter* DynamicBeamTemplate = LoadObject<UNiagaraEmitter>(nullptr, kDynamicBeamTemplatePath);
	UNiagaraEmitter* SimpleSpriteTemplate = LoadObject<UNiagaraEmitter>(nullptr, kSimpleSpriteBurstTemplatePath);
	if (!IsValid(DynamicBeamTemplate) || !IsValid(SimpleSpriteTemplate))
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Missing Niagara emitter templates DynamicBeam (%p) or SimpleSpriteBurst (%p)."), DynamicBeamTemplate, SimpleSpriteTemplate);
		return 1;
	}

	UPackage* SystemPackage = CreatePackage(kSystemPackageName);
	if (!IsValid(SystemPackage))
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to create package %s"), kSystemPackageName);
		return 1;
	}
	SystemPackage->FullyLoad();

	const FName SystemAssetName = FPackageName::GetShortFName(kSystemPackageName);
	if (UObject* ExistingObj = StaticFindObjectFast(UObject::StaticClass(), SystemPackage, SystemAssetName))
	{
		ExistingObj->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
	}

	UNiagaraSystem* System = NewObject<UNiagaraSystem>(SystemPackage, SystemAssetName, RF_Public | RF_Standalone | RF_Transactional);
	if (!IsValid(System))
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to construct UNiagaraSystem"));
		return 1;
	}
	UNiagaraSystemFactoryNew::InitializeSystem(System, true);
	System->bFixedBounds = true;
	System->SetFixedBounds(FBox(FVector(-12000.0), FVector(12000.0)));

	// Define exposed User Parameters matching ULaserPointerComponent::TickComponent
	const FNiagaraVariable UserBeamStart(FNiagaraTypeDefinition::GetPositionDef(), FName(TEXT("User.BeamStart")));
	const FNiagaraVariable UserBeamEnd(FNiagaraTypeDefinition::GetPositionDef(), FName(TEXT("User.BeamEnd")));
	const FNiagaraVariable UserBeamColor(FNiagaraTypeDefinition::GetColorDef(), FName(TEXT("User.BeamColor")));
	const FNiagaraVariable UserHasHit(FNiagaraTypeDefinition::GetBoolDef(), FName(TEXT("User.bHasHit")));

	FNiagaraUserRedirectionParameterStore& ExposedParams = System->GetExposedParameters();
	ExposedParams.AddParameter(UserBeamStart, true, true);
	ExposedParams.AddParameter(UserBeamEnd, true, true);
	ExposedParams.AddParameter(UserBeamColor, true, true);
	ExposedParams.AddParameter(UserHasHit, true, true);
	ExposedParams.SetPositionParameterValue(FVector::ZeroVector, UserBeamStart.GetName());
	ExposedParams.SetPositionParameterValue(FVector(1000.0, 0.0, 0.0), UserBeamEnd.GetName());
	const FLinearColor DefaultOrange(0.98f, 0.32f, 0.02f, 1.0f);
	ExposedParams.SetParameterData(reinterpret_cast<const uint8*>(&DefaultOrange), UserBeamColor, false);
	const FNiagaraBool DefaultHasHit(false);
	ExposedParams.SetParameterData(reinterpret_cast<const uint8*>(&DefaultHasHit), UserHasHit, false);

	const TSet<FNiagaraVariableBase> KnownUserParams = {
		UserBeamStart,
		UserBeamEnd,
		UserBeamColor,
		UserHasHit
	};

	// Add Emitter 1 (Beam Ribbon) & Emitter 2 (Impact Dot)
	const FGuid BeamHandleId = FNiagaraEditorUtilities::AddEmitterToSystem(
		*System,
		*DynamicBeamTemplate,
		DynamicBeamTemplate->GetExposedVersion().VersionGuid);
	const FGuid DotHandleId = FNiagaraEditorUtilities::AddEmitterToSystem(
		*System,
		*SimpleSpriteTemplate,
		SimpleSpriteTemplate->GetExposedVersion().VersionGuid);

	FNiagaraEmitterHandle* BeamHandle = System->GetEmitterHandles().FindByPredicate(
		[&](const FNiagaraEmitterHandle& Handle) { return Handle.GetId() == BeamHandleId; });
	FNiagaraEmitterHandle* DotHandle = System->GetEmitterHandles().FindByPredicate(
		[&](const FNiagaraEmitterHandle& Handle) { return Handle.GetId() == DotHandleId; });

	if (BeamHandle == nullptr || DotHandle == nullptr)
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to locate newly added emitter handles."));
		return 1;
	}

	BeamHandle->SetName(FName(TEXT("LaserBeamRibbon")), *System);
	DotHandle->SetName(FName(TEXT("LaserImpactDot")), *System);

	// -------------------------------------------------------------------------
	// Configure Emitter 1: LaserBeamRibbon
	// -------------------------------------------------------------------------
	{
		FVersionedNiagaraEmitterData* BeamData = BeamHandle->GetEmitterData();
		UNiagaraScriptSource* BeamSource = BeamData ? Cast<UNiagaraScriptSource>(BeamData->GraphSource) : nullptr;
		UNiagaraGraph* BeamGraph = BeamSource ? BeamSource->NodeGraph : nullptr;
		if (!BeamData || !BeamGraph)
		{
			UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("LaserBeamRibbon missing EmitterData or Graph."));
			return 1;
		}
		BeamData->bLocalSpace = false;
		const FString BeamUniqueName = BeamHandle->GetInstance().Emitter->GetUniqueEmitterName();
		DumpEmitterStack(*BeamHandle, BeamData, BeamGraph);

		for (UNiagaraRendererProperties* Renderer : BeamData->GetRenderers())
		{
			if (UNiagaraRibbonRendererProperties* Ribbon = Cast<UNiagaraRibbonRendererProperties>(Renderer))
			{
				Ribbon->Modify();
				Ribbon->Material = BeamMat;
			}
		}

		if (UNiagaraNodeOutput* EmitterUpdateOut = BeamGraph->FindEquivalentOutputNode(ENiagaraScriptUsage::EmitterUpdateScript))
		{
			TArray<UNiagaraNodeFunctionCall*> Modules;
			CollectStackModules(EmitterUpdateOut, Modules);
			FCompileConstantResolver Resolver(BeamHandle->GetInstance(), ENiagaraScriptUsage::EmitterUpdateScript);
			TArray<UNiagaraScript*> EmitterUpdateScripts;
			CollectAffectedScripts(*System, *BeamData, ENiagaraScriptUsage::EmitterUpdateScript, EmitterUpdateScripts);

			if (UNiagaraNodeFunctionCall* BeamSetupNode = FindModuleByNameContains(Modules, TEXT("BeamEmitterSetup")))
			{
				UpgradeModuleToExposedVersion(*BeamSetupNode, Resolver);

				SetStaticSwitchPinValue(*BeamSetupNode, Resolver, TEXT("Absolute Beam Start"), TEXT("true"));
				SetStaticSwitchPinValue(*BeamSetupNode, Resolver, TEXT("Absolute Beam End"), TEXT("true"));

				auto WireEndpoint = [&](const FString& EndpointInputName, const FNiagaraVariableBase& UserParam) -> bool
				{
					FNiagaraVariable EndpointVar;
					if (!FindStackInputByName(*BeamSetupNode, Resolver, EndpointInputName, EndpointVar))
					{
						return false;
					}
					UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("BeamEmitterSetup input '%s' has resolved name '%s' and type '%s'"),
						*EndpointInputName, *EndpointVar.GetName().ToString(), *EndpointVar.GetType().GetName());

					if (EndpointVar.GetType() == UserParam.GetType())
					{
						return LinkInputToUserParam(
							*BeamSetupNode,
							BeamGraph,
							Resolver,
							BeamUniqueName,
							ENiagaraScriptUsage::EmitterUpdateScript,
							EmitterUpdateScripts,
							EndpointInputName,
							UserParam,
							KnownUserParams);
					}

					UNiagaraNodeFunctionCall* ConvertNode = nullptr;
					return SetInputDynamicScript(
							*BeamSetupNode,
							BeamGraph,
							Resolver,
							BeamUniqueName,
							ENiagaraScriptUsage::EmitterUpdateScript,
							EmitterUpdateScripts,
							EndpointInputName,
							kDynConvertPositionToVector,
							ConvertNode)
						&& LinkInputToUserParam(
							*ConvertNode,
							BeamGraph,
							Resolver,
							BeamUniqueName,
							ENiagaraScriptUsage::EmitterUpdateScript,
							EmitterUpdateScripts,
							TEXT("Input Position"),
							UserParam,
							KnownUserParams);
				};

				if (!WireEndpoint(TEXT("Beam Start"), UserBeamStart)
					|| !WireEndpoint(TEXT("Beam End"), UserBeamEnd))
				{
					UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to wire BeamEmitterSetup Start/End."));
					return 1;
				}
			}
			else
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("BeamEmitterSetup module missing on DynamicBeam template."));
				return 1;
			}

			if (UNiagaraNodeFunctionCall* SpawnBurstNode = FindModuleByNameContains(Modules, TEXT("SpawnBurst")))
			{
				SetStaticSwitchPinValue(*SpawnBurstNode, Resolver, TEXT("LoopCountLimit"), TEXT("true"));
				SetInputRapidIterationValue<int32>(
					*SpawnBurstNode,
					Resolver,
					BeamUniqueName,
					ENiagaraScriptUsage::EmitterUpdateScript,
					EmitterUpdateScripts,
					TEXT("Loop Count Limit"),
					1);
			}
		}

		if (UNiagaraNodeOutput* ParticleSpawnOut = BeamGraph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleSpawnScript))
		{
			TArray<UNiagaraNodeFunctionCall*> Modules;
			CollectStackModules(ParticleSpawnOut, Modules);
			FCompileConstantResolver Resolver(BeamHandle->GetInstance(), ENiagaraScriptUsage::ParticleSpawnScript);
			TArray<UNiagaraScript*> ParticleSpawnScripts;
			CollectAffectedScripts(*System, *BeamData, ENiagaraScriptUsage::ParticleSpawnScript, ParticleSpawnScripts);

			if (UNiagaraNodeFunctionCall* SpawnBeamNode = FindModuleByNameContains(Modules, TEXT("SpawnBeam")))
			{
				UpgradeModuleToExposedVersion(*SpawnBeamNode, Resolver);
			}

			if (UNiagaraNodeFunctionCall* BeamWidthNode = FindModuleByNameContains(Modules, TEXT("BeamWidth")))
			{
				SetInputRapidIterationValue<float>(
					*BeamWidthNode,
					Resolver,
					BeamUniqueName,
					ENiagaraScriptUsage::ParticleSpawnScript,
					ParticleSpawnScripts,
					TEXT("Beam Width"),
					2.0f);
			}
		}

		if (UNiagaraNodeOutput* ParticleUpdateOut = BeamGraph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleUpdateScript))
		{
			TArray<UNiagaraNodeFunctionCall*> Modules;
			CollectStackModules(ParticleUpdateOut, Modules);
			FCompileConstantResolver Resolver(BeamHandle->GetInstance(), ENiagaraScriptUsage::ParticleUpdateScript);
			TArray<UNiagaraScript*> ParticleUpdateScripts;
			CollectAffectedScripts(*System, *BeamData, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts);

			if (UNiagaraNodeFunctionCall* UpdateBeamNode = FindModuleByNameContains(Modules, TEXT("UpdateBeam")))
			{
				UpgradeModuleToExposedVersion(*UpdateBeamNode, Resolver);
			}

			if (UNiagaraNodeFunctionCall* ParticleStateNode = FindModuleByNameContains(Modules, TEXT("ParticleState")))
			{
				FNiagaraStackGraphUtilities::SetModuleIsEnabled(*ParticleStateNode, false);
			}
			if (UNiagaraNodeFunctionCall* ColorNode = FindModuleByNameContains(Modules, TEXT("Color")))
			{
				FNiagaraStackGraphUtilities::SetModuleIsEnabled(*ColorNode, false);
			}

			const TArray<FNiagaraVariable> BeamAssignVars = {
				FNiagaraVariable(FNiagaraTypeDefinition::GetColorDef(), FName(TEXT("Particles.Color"))),
				FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), FName(TEXT("Particles.RibbonWidth")))
			};
			const TArray<FString> BeamAssignDefaults = {
				TEXT("(R=0.980000,G=0.320000,B=0.020000,A=1.000000)"),
				TEXT("2.0")
			};
			UNiagaraNodeAssignment* BeamAssignNode = FNiagaraStackGraphUtilities::AddParameterModuleToStack(
				BeamAssignVars,
				*ParticleUpdateOut,
				INDEX_NONE,
				BeamAssignDefaults);
			if (!IsValid(BeamAssignNode)
				|| !LinkInputToUserParam(
					*BeamAssignNode,
					BeamGraph,
					Resolver,
					BeamUniqueName,
					ENiagaraScriptUsage::ParticleUpdateScript,
					ParticleUpdateScripts,
					TEXT("Color"),
					UserBeamColor,
					KnownUserParams))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to wire LaserBeamRibbon Particles.Color assignment."));
				return 1;
			}
		}

		FinalizeGraphEdits(BeamGraph);
	}

	// -------------------------------------------------------------------------
	// Configure Emitter 2: LaserImpactDot
	// -------------------------------------------------------------------------
	{
		FVersionedNiagaraEmitterData* DotData = DotHandle->GetEmitterData();
		UNiagaraScriptSource* DotSource = DotData ? Cast<UNiagaraScriptSource>(DotData->GraphSource) : nullptr;
		UNiagaraGraph* DotGraph = DotSource ? DotSource->NodeGraph : nullptr;
		if (!DotData || !DotGraph)
		{
			UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("LaserImpactDot missing EmitterData or Graph."));
			return 1;
		}
		DotData->bLocalSpace = false;
		const FString DotUniqueName = DotHandle->GetInstance().Emitter->GetUniqueEmitterName();
		DumpEmitterStack(*DotHandle, DotData, DotGraph);

		for (UNiagaraRendererProperties* Renderer : DotData->GetRenderers())
		{
			if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
			{
				Sprite->Modify();
				Sprite->Material = DotMat;
			}
		}

		if (UNiagaraNodeOutput* EmitterUpdateOut = DotGraph->FindEquivalentOutputNode(ENiagaraScriptUsage::EmitterUpdateScript))
		{
			TArray<UNiagaraNodeFunctionCall*> Modules;
			CollectStackModules(EmitterUpdateOut, Modules);
			FCompileConstantResolver Resolver(DotHandle->GetInstance(), ENiagaraScriptUsage::EmitterUpdateScript);
			TArray<UNiagaraScript*> EmitterUpdateScripts;
			CollectAffectedScripts(*System, *DotData, ENiagaraScriptUsage::EmitterUpdateScript, EmitterUpdateScripts);

			if (UNiagaraNodeFunctionCall* EmitterStateNode = FindModuleByNameContains(Modules, TEXT("EmitterState")))
			{
				SetStaticSwitchPinValue(*EmitterStateNode, Resolver, TEXT("Loop Behavior"), TEXT("NewEnumerator0"));
			}

			if (UNiagaraNodeFunctionCall* SpawnBurstNode = FindModuleByNameContains(Modules, TEXT("SpawnBurst")))
			{
				SetStaticSwitchPinValue(*SpawnBurstNode, Resolver, TEXT("LoopCountLimit"), TEXT("true"));
				SetInputRapidIterationValue<int32>(
					*SpawnBurstNode,
					Resolver,
					DotUniqueName,
					ENiagaraScriptUsage::EmitterUpdateScript,
					EmitterUpdateScripts,
					TEXT("Spawn Count"),
					1);
				SetInputRapidIterationValue<int32>(
					*SpawnBurstNode,
					Resolver,
					DotUniqueName,
					ENiagaraScriptUsage::EmitterUpdateScript,
					EmitterUpdateScripts,
					TEXT("Loop Count Limit"),
					1);
			}
		}

		if (UNiagaraNodeOutput* ParticleSpawnOut = DotGraph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleSpawnScript))
		{
			TArray<UNiagaraNodeFunctionCall*> Modules;
			CollectStackModules(ParticleSpawnOut, Modules);
			FCompileConstantResolver Resolver(DotHandle->GetInstance(), ENiagaraScriptUsage::ParticleSpawnScript);
			TArray<UNiagaraScript*> ParticleSpawnScripts;
			CollectAffectedScripts(*System, *DotData, ENiagaraScriptUsage::ParticleSpawnScript, ParticleSpawnScripts);

			if (UNiagaraNodeFunctionCall* InitNode = FindModuleByNameContains(Modules, TEXT("InitializeParticle")))
			{
				SetInputRapidIterationValue<FLinearColor>(
					*InitNode,
					Resolver,
					DotUniqueName,
					ENiagaraScriptUsage::ParticleSpawnScript,
					ParticleSpawnScripts,
					TEXT("Color"),
					FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
			}
		}

		if (UNiagaraNodeOutput* ParticleUpdateOut = DotGraph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleUpdateScript))
		{
			TArray<UNiagaraNodeFunctionCall*> Modules;
			CollectStackModules(ParticleUpdateOut, Modules);
			FCompileConstantResolver Resolver(DotHandle->GetInstance(), ENiagaraScriptUsage::ParticleUpdateScript);
			TArray<UNiagaraScript*> ParticleUpdateScripts;
			CollectAffectedScripts(*System, *DotData, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts);

			if (UNiagaraNodeFunctionCall* ParticleStateNode = FindModuleByNameContains(Modules, TEXT("ParticleState")))
			{
				FNiagaraStackGraphUtilities::SetModuleIsEnabled(*ParticleStateNode, false);
			}
			if (UNiagaraNodeFunctionCall* ScaleColorNode = FindModuleByNameContains(Modules, TEXT("ScaleColor")))
			{
				FNiagaraStackGraphUtilities::SetModuleIsEnabled(*ScaleColorNode, false);
			}
			if (UNiagaraNodeFunctionCall* SolveNode = FindModuleByNameContains(Modules, TEXT("SolveForces")))
			{
				FNiagaraStackGraphUtilities::SetModuleIsEnabled(*SolveNode, false);
			}

			const TArray<FNiagaraVariable> DotAssignVars = {
				FNiagaraVariable(FNiagaraTypeDefinition::GetPositionDef(), FName(TEXT("Particles.Position"))),
				FNiagaraVariable(FNiagaraTypeDefinition::GetVec2Def(), FName(TEXT("Particles.SpriteSize"))),
				FNiagaraVariable(FNiagaraTypeDefinition::GetColorDef(), FName(TEXT("Particles.Color")))
			};
			const TArray<FString> DotAssignDefaults = {
				TEXT("(X=0.0,Y=0.0,Z=0.0)"),
				TEXT("(X=10.0,Y=10.0)"),
				TEXT("(R=0.0,G=0.0,B=0.0,A=0.0)")
			};
			UNiagaraNodeAssignment* DotAssignNode = FNiagaraStackGraphUtilities::AddParameterModuleToStack(
				DotAssignVars,
				*ParticleUpdateOut,
				INDEX_NONE,
				DotAssignDefaults);

			if (!IsValid(DotAssignNode))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to add LaserImpactDot Set Parameters node."));
				return 1;
			}

			if (!LinkInputToUserParam(
					*DotAssignNode,
					DotGraph,
					Resolver,
					DotUniqueName,
					ENiagaraScriptUsage::ParticleUpdateScript,
					ParticleUpdateScripts,
					TEXT("Position"),
					UserBeamEnd,
					KnownUserParams))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to link LaserImpactDot Position."));
				return 1;
			}

			// Wire distance-scaled SpriteSize: clamp(Distance(BeamStart, BeamEnd) * 0.014, 5.5, 32.0)
			UNiagaraNodeFunctionCall* Vec2Node = nullptr;
			UNiagaraNodeFunctionCall* ClampNode = nullptr;
			UNiagaraNodeFunctionCall* MulNode = nullptr;
			UNiagaraNodeFunctionCall* DistNode = nullptr;

			if (!SetInputDynamicScript(*DotAssignNode, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("SpriteSize"), kDynVector2DFromFloat, Vec2Node)
				|| !SetInputDynamicScript(*Vec2Node, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("Value"), kDynClampFloat, ClampNode)
				|| !SetInputDynamicScript(*ClampNode, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("Float"), kDynMultiplyFloat, MulNode)
				|| !SetInputDynamicScript(*MulNode, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("A"), kDynDistBetweenPositions, DistNode)
				|| !LinkInputToUserParam(*DistNode, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("A"), UserBeamStart, KnownUserParams)
				|| !LinkInputToUserParam(*DistNode, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("B"), UserBeamEnd, KnownUserParams))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to wire LaserImpactDot SpriteSize dynamic input chain."));
				return 1;
			}

			if (!SetInputRapidIterationValue<float>(*ClampNode, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("Min"), 5.5f)
				|| !SetInputRapidIterationValue<float>(*ClampNode, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("Max"), 32.0f)
				|| !SetInputRapidIterationValue<float>(*MulNode, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("B"), 0.014f))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to set LaserImpactDot size constants."));
				return 1;
			}

			// Wire Color gated by User.bHasHit
			UNiagaraNodeFunctionCall* ColorBoolNode = nullptr;
			if (!SetInputDynamicScript(*DotAssignNode, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("Color"), kDynCustomColorFromBool, ColorBoolNode)
				|| !LinkInputToUserParam(*ColorBoolNode, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("Bool"), UserHasHit, KnownUserParams)
				|| !LinkInputToUserParam(*ColorBoolNode, DotGraph, Resolver, DotUniqueName, ENiagaraScriptUsage::ParticleUpdateScript, ParticleUpdateScripts, TEXT("True Color"), UserBeamColor, KnownUserParams)
				|| !SetInputRapidIterationValue<FLinearColor>(
					*ColorBoolNode,
					Resolver,
					DotUniqueName,
					ENiagaraScriptUsage::ParticleUpdateScript,
					ParticleUpdateScripts,
					TEXT("False Color"),
					FLinearColor(0.0f, 0.0f, 0.0f, 0.0f)))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to wire LaserImpactDot Color gating."));
				return 1;
			}
		}

		FinalizeGraphEdits(DotGraph);
	}

	System->MarkPackageDirty();
	System->RequestCompile(/*bForce=*/true);
	System->WaitForCompilationComplete(/*bIncludingGPUShaders=*/false, /*bShowProgress=*/false);

	bool bAllCompiled = true;
	bAllCompiled &= CheckScriptCompilation(TEXT("SystemSpawn"), System->GetSystemSpawnScript());
	bAllCompiled &= CheckScriptCompilation(TEXT("SystemUpdate"), System->GetSystemUpdateScript());
	for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		if (const FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
		{
			const FString Prefix = Handle.GetName().ToString();
			bAllCompiled &= CheckScriptCompilation(Prefix + TEXT(".ParticleSpawn"), Data->SpawnScriptProps.Script);
			bAllCompiled &= CheckScriptCompilation(Prefix + TEXT(".ParticleUpdate"), Data->UpdateScriptProps.Script);
		}
	}
	const bool bHasPending = System->HasOutstandingCompilationRequests();
	const int32 NumHandles = System->GetEmitterHandles().Num();
	UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("HasOutstandingCompilationRequests=%s, EmitterHandles=%d"), bHasPending ? TEXT("true") : TEXT("false"), NumHandles);
	bAllCompiled &= (!bHasPending && NumHandles == 2);

	auto AuditHlslParams = [](const FString& Label, const UNiagaraScript* Script, TArrayView<const TCHAR* const> RequiredTokens, TArrayView<const TCHAR* const> ForbiddenTokens) -> bool
	{
		if (!IsValid(Script))
		{
			return false;
		}
		const FString& Hlsl = Script->GetVMExecutableData().LastHlslTranslation;
		if (Hlsl.IsEmpty())
		{
			UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("[%s] HLSL translation is empty!"), *Label);
			return false;
		}
		UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("[%s] HLSL length = %d"), *Label, Hlsl.Len());
		TArray<FString> Lines;
		Hlsl.ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			if (Line.Contains(TEXT("User_BeamStart"))
				|| Line.Contains(TEXT("User_BeamEnd"))
				|| Line.Contains(TEXT("User_BeamColor"))
				|| Line.Contains(TEXT("User_bHasHit"))
				|| Line.Contains(TEXT("Context.Map.User.BeamStart"))
				|| Line.Contains(TEXT("Context.Map.User.BeamEnd"))
				|| Line.Contains(TEXT("Emitter_BeamStart"))
				|| Line.Contains(TEXT("Emitter_BeamEnd"))
				|| Line.Contains(TEXT("BeamEmitterSetup.BeamStart ="))
				|| Line.Contains(TEXT("BeamEmitterSetup.BeamEnd ="))
				|| Line.Contains(TEXT("Constants_LaserBeamRibbon_BeamEmitterSetup")))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("[%s] HLSL: %s"), *Label, *Line);
			}
		}

		bool bPassed = true;
		for (const TCHAR* Token : RequiredTokens)
		{
			if (!Hlsl.Contains(Token, ESearchCase::CaseSensitive))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("[%s] HLSL missing required token '%s'"), *Label, Token);
				bPassed = false;
			}
		}
		for (const TCHAR* Token : ForbiddenTokens)
		{
			if (Hlsl.Contains(Token, ESearchCase::CaseSensitive))
			{
				UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("[%s] HLSL contains forbidden stale token '%s'"), *Label, Token);
				bPassed = false;
			}
		}
		return bPassed;
	};

	if (const UNiagaraScript* SysUpdateScript = System->GetSystemUpdateScript())
	{
		bool bFoundBeamStartDataSet = false;
		bool bFoundBeamEndDataSet = false;
		for (const TPair<FName, FNiagaraParameters>& Pair : SysUpdateScript->GetVMExecutableData().DataSetToParameters)
		{
			for (const FNiagaraVariable& Var : Pair.Value.Parameters)
			{
				const FString VarNameStr = Var.GetName().ToString();
				if (VarNameStr.StartsWith(TEXT("User.")))
				{
					UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("[SystemUpdate DataSetToParameters:%s] %s (%s)"),
						*Pair.Key.ToString(), *VarNameStr, *Var.GetType().GetName());
				}
				if (Var.GetName() == UserBeamStart.GetName() && Var.GetType() == FNiagaraTypeDefinition::GetPositionDef())
				{
					bFoundBeamStartDataSet = true;
				}
				if (Var.GetName() == UserBeamEnd.GetName() && Var.GetType() == FNiagaraTypeDefinition::GetPositionDef())
				{
					bFoundBeamEndDataSet = true;
				}
			}
		}
		if (!bFoundBeamStartDataSet || !bFoundBeamEndDataSet)
		{
			UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("SystemUpdate DataSetToParameters missing NiagaraPosition User params (BeamStart=%s BeamEnd=%s)"),
				bFoundBeamStartDataSet ? TEXT("true") : TEXT("false"),
				bFoundBeamEndDataSet ? TEXT("true") : TEXT("false"));
			bAllCompiled = false;
		}
	}

	const TCHAR* SysUpdateRequired[] = {
		TEXT("Context.Map.User.BeamStart"),
		TEXT("Context.Map.User.BeamEnd"),
		TEXT("Context.Map.BeamEmitterSetup.BeamStart = Context.Map.User.BeamStart;"),
		TEXT("Context.Map.BeamEmitterSetup.BeamEnd = Context.Map.User.BeamEnd;")
	};
	const TCHAR* SysUpdateForbidden[] = {
		TEXT("Constants_LaserBeamRibbon_BeamEmitterSetup_BeamStart"),
		TEXT("Constants_LaserBeamRibbon_BeamEmitterSetup_Beam_Start"),
		TEXT("Constants_LaserBeamRibbon_BeamEmitterSetup_BeamEnd"),
		TEXT("Constants_LaserBeamRibbon_BeamEmitterSetup_Beam_End")
	};
	const TCHAR* BeamParticleSpawnRequired[] = { TEXT("Emitter_BeamStart"), TEXT("Emitter_BeamEnd") };
	const TCHAR* BeamParticleUpdateRequired[] = { TEXT("Emitter_BeamStart"), TEXT("Emitter_BeamEnd"), TEXT("User_BeamColor") };
	const TCHAR* DotParticleUpdateRequired[] = { TEXT("User_BeamStart"), TEXT("User_BeamEnd"), TEXT("User_BeamColor"), TEXT("User_bHasHit") };

	bAllCompiled &= AuditHlslParams(TEXT("SystemUpdate"), System->GetSystemUpdateScript(), SysUpdateRequired, SysUpdateForbidden);
	bAllCompiled &= AuditHlslParams(TEXT("LaserBeamRibbon.ParticleSpawn"), BeamHandle->GetEmitterData()->SpawnScriptProps.Script, BeamParticleSpawnRequired, {});
	bAllCompiled &= AuditHlslParams(TEXT("LaserBeamRibbon.ParticleUpdate"), BeamHandle->GetEmitterData()->UpdateScriptProps.Script, BeamParticleUpdateRequired, {});
	bAllCompiled &= AuditHlslParams(TEXT("LaserImpactDot.ParticleUpdate"), DotHandle->GetEmitterData()->UpdateScriptProps.Script, DotParticleUpdateRequired, {});

	if (!bAllCompiled)
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("One or more Niagara scripts failed compilation or HLSL parameter audit; aborting save."));
		return 1;
	}

	const FString PackageFilename = FPackageName::LongPackageNameToFilename(
		kSystemPackageName,
		FPackageName::GetAssetPackageExtension());

	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.SaveFlags = SAVE_NoError;
	if (!UPackage::SavePackage(SystemPackage, System, *PackageFilename, SaveArgs))
	{
		UE_LOG(LogLaserPointerVFXBuilder, Error, TEXT("Failed to save %s to %s"), kSystemPackageName, *PackageFilename);
		return 1;
	}

	FAssetRegistryModule::AssetCreated(System);
	UE_LOG(LogLaserPointerVFXBuilder, Display, TEXT("Successfully built, compiled, and saved %s (%s)"), kSystemPackageName, *PackageFilename);
	return 0;
}
