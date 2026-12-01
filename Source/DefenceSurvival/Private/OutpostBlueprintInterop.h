#pragma once

#include "CoreMinimal.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace OutpostBlueprint
{
    inline bool InvokeNoArgs(UObject* Target, FName Name)
    {
        UFunction* Function = IsValid(Target) ? Target->FindFunction(Name) : nullptr;
        if (!Function || Function->NumParms != 0)
        {
            return false;
        }
        Target->ProcessEvent(Function, nullptr);
        return true;
    }

    template<typename PropertyType, typename ValueType>
    bool Write(UObject* Target, FName Name, const ValueType& Value)
    {
        if (!IsValid(Target)) return false;
        const auto* Property = FindFProperty<PropertyType>(Target->GetClass(), Name);
        if (!Property) return false;
        Property->SetPropertyValue_InContainer(Target, Value);
        return true;
    }

    template<typename ValueType>
    bool SetInput(UFunction* Function, FStructOnScope& Parameters, FName Name, const ValueType& Value)
    {
        const auto* Property = FindFProperty<FStructProperty>(Function, Name);
        if (!Property || !Property->HasAnyPropertyFlags(CPF_Parm) ||
            Property->HasAnyPropertyFlags(CPF_OutParm) || Property->Struct != TBaseStructure<ValueType>::Get())
        {
            return false;
        }
        *Property->ContainerPtrToValuePtr<ValueType>(Parameters.GetStructMemory()) = Value;
        return true;
    }
}
