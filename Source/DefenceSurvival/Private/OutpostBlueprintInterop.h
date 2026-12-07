#pragma once

#include "CoreMinimal.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace OutpostBlueprint
{
    // The remaining weapon and animation Blueprint graphs still consume these fields.
    template<typename Property, typename Value>
    Value Read(const UObject* Target, FName Name, Value Fallback)
    {
        if (IsValid(Target))
        {
            if (const auto* Field = FindFProperty<Property>(Target->GetClass(), Name))
                return Field->GetPropertyValue_InContainer(Target);
        }
        return Fallback;
    }

    inline double Number(const UObject* Target, FName Name, double Fallback = 0.0)
    {
        return Read<FDoubleProperty>(Target, Name, Fallback);
    }

    inline bool Flag(const UObject* Target, FName Name)
    {
        return Read<FBoolProperty>(Target, Name, false);
    }

    template<typename T>
    T* Object(const UObject* Target, FName Name)
    {
        if (IsValid(Target))
        {
            if (const auto* Field = FindFProperty<FObjectPropertyBase>(Target->GetClass(), Name))
                return Cast<T>(Field->GetObjectPropertyValue_InContainer(Target));
        }
        return nullptr;
    }

    template<typename T>
    T* Structure(UObject* Target, FName Name)
    {
        if (IsValid(Target))
        {
            if (const auto* Field = FindFProperty<FStructProperty>(Target->GetClass(), Name);
                Field && Field->Struct == TBaseStructure<T>::Get())
                return Field->ContainerPtrToValuePtr<T>(Target);
        }
        return nullptr;
    }

    inline bool SetObject(UObject* Target, FName Name, UObject* Value)
    {
        if (!IsValid(Target)) return false;
        const auto* Property = FindFProperty<FObjectPropertyBase>(Target->GetClass(), Name);
        if (!Property || (Value && !Value->IsA(Property->PropertyClass))) return false;
        Property->SetObjectPropertyValue_InContainer(Target, Value);
        return true;
    }

    inline int64 EnumValue(const UObject* Target, FName Name, int64 Fallback = 0)
    {
        if (!IsValid(Target)) return Fallback;
        if (const auto* Property = FindFProperty<FEnumProperty>(Target->GetClass(), Name))
            return Property->GetUnderlyingProperty()->GetSignedIntPropertyValue(Property->ContainerPtrToValuePtr<void>(Target));
        return Read<FByteProperty>(Target, Name, static_cast<uint8>(Fallback));
    }

    inline void SetEnumValue(UObject* Target, FName Name, uint8 Value)
    {
        if (const auto* Property = FindFProperty<FEnumProperty>(Target->GetClass(), Name))
        {
            Property->GetUnderlyingProperty()->SetIntPropertyValue(Property->ContainerPtrToValuePtr<void>(Target), static_cast<uint64>(Value));
            return;
        }
        if (const auto* Property = FindFProperty<FByteProperty>(Target->GetClass(), Name))
            Property->SetPropertyValue_InContainer(Target, Value);
    }

    template<typename T>
    bool WriteStructure(UObject* Target, FName Name, const T& Value)
    {
        if (auto* Field = Structure<T>(Target, Name))
        {
            *Field = Value;
            return true;
        }
        return false;
    }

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
