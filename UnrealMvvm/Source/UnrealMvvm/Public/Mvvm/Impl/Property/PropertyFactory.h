// Copyright Andrei Sudarikov. All Rights Reserved.

#pragma once

#include "Runtime/Launch/Resources/Version.h"
#include "Misc/EngineVersionComparison.h"
#include "UObject/TextProperty.h"
#include "UObject/GarbageCollection.h"
#include "Mvvm/Impl/Property/ValueTypeTraits.h"

namespace UnrealMvvm_Impl
{

    namespace Details
    {
        /*
         * This class creates FProperty objects based on requested TValue
         */
        template <typename TValue, typename = void>
        struct TPropertyFactory
        {
            static constexpr bool IsSupportedByUnreal = false;
            static constexpr bool ContainsObjectReference = false;

            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName)
            {
            }
        };

#if UE_VERSION_OLDER_THAN(5,8,0)
        template <typename TClass>
        UClass* StaticClassWrapper() { return TClass::StaticClass(); }

        template <typename TStruct>
        UScriptStruct* StaticStructWrapper() { return TStruct::StaticStruct(); }
#else
        template <typename TClass>
        UClass* StaticClassWrapper(ETypeConstructPhase) { return TClass::StaticClass(); }

        template <typename TStruct>
        UScriptStruct* StaticStructWrapper(ETypeConstructPhase) { return TStruct::StaticStruct(); }
#endif

#if ENGINE_MINOR_VERSION >= 8
    #define COMMON_PROPERTY_PARAMS(PropertyGenType, ...) \
        Scope, { TCHAR_TO_UTF8(*DebugName.ToString()), nullptr, EPropertyFlags::CPF_None, UECodeGen_Private::EPropertyGenFlags:: PropertyGenType, nullptr, nullptr, 1, ##__VA_ARGS__ }
#elif ENGINE_MINOR_VERSION >= 3
    #define COMMON_PROPERTY_PARAMS(PropertyGenType, ...) \
        Scope, { TCHAR_TO_UTF8(*DebugName.ToString()), nullptr, EPropertyFlags::CPF_None, UECodeGen_Private::EPropertyGenFlags:: PropertyGenType, EObjectFlags::RF_Transient, nullptr, nullptr, 1, ##__VA_ARGS__ }
#else
    #define COMMON_PROPERTY_PARAMS(PropertyGenType, ...) \
        Scope, { TCHAR_TO_UTF8(*DebugName.ToString()), nullptr, EPropertyFlags::CPF_None, UECodeGen_Private::EPropertyGenFlags:: PropertyGenType, EObjectFlags::RF_Transient, 1, nullptr, nullptr, ##__VA_ARGS__ }
#endif

#define DECLARE_SIMPLE_PROPERTY_INNER(PropertyType, PropertyGenType) \
    new PropertyType(COMMON_PROPERTY_PARAMS( PropertyGenType, FieldOffset ));

#define DECLARE_WRAPPER_PROPERTY_INNER(PropertyType, PropertyGenType, InnerClass) \
    new PropertyType(COMMON_PROPERTY_PARAMS( PropertyGenType, FieldOffset, &InnerClass ));

#define DECLARE_SIMPLE_PROPERTY(VariableType, PropertyType, PropertyGenType) \
        template <> \
        struct TPropertyFactory<VariableType> \
        { \
            static constexpr bool IsSupportedByUnreal = true; \
            static constexpr bool ContainsObjectReference = false; \
            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName) \
            { \
                DECLARE_SIMPLE_PROPERTY_INNER(PropertyType, PropertyGenType); \
            } \
        }

#define DECLARE_WRAPPER_PROPERTY(VariableType, PropertyType, PropertyGenType, ContainsReference, InnerClass) \
        template <typename TValue> \
        struct TPropertyFactory<VariableType> \
        { \
            static constexpr bool IsSupportedByUnreal = true; \
            static constexpr bool ContainsObjectReference = ContainsReference; \
            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName) \
            { \
                DECLARE_WRAPPER_PROPERTY_INNER(PropertyType, PropertyGenType, InnerClass); \
            } \
        }

#if UE_VERSION_OLDER_THAN(5,5,0)
        // We have to use this hack, because Epic "forgot" to export constructor of FTextProperty that we were using. So we create our own property that may contain FText
        // It doesn't behave like proper FTextProperty, but we use it only to calculate sizes of TMap entries, so it doesn't matter
        class FFakeTextProperty : public FTextProperty_Super
        {
        public:
            FFakeTextProperty(FFieldVariant InOwner, const UECodeGen_Private::FTextPropertyParams& Prop)
                : FTextProperty_Super(InOwner, (const UECodeGen_Private::FPropertyParamsBaseWithOffset&)Prop)
            {}
        };
        DECLARE_SIMPLE_PROPERTY(FText, FFakeTextProperty, Text); // should be FTextProperty, but its constructor is not exported in 5.3
#else
        DECLARE_SIMPLE_PROPERTY(FText, FTextProperty, Text);
#endif

        DECLARE_SIMPLE_PROPERTY(uint8, FByteProperty, Byte);
        DECLARE_SIMPLE_PROPERTY(double, FDoubleProperty, Double);
        DECLARE_SIMPLE_PROPERTY(float, FFloatProperty, Float);
        DECLARE_SIMPLE_PROPERTY(int16, FInt16Property, Int16);
        DECLARE_SIMPLE_PROPERTY(int64, FInt64Property, Int64);
        DECLARE_SIMPLE_PROPERTY(int8, FInt8Property, Int8);
        DECLARE_SIMPLE_PROPERTY(int32, FIntProperty, Int);
        DECLARE_SIMPLE_PROPERTY(FName, FNameProperty, Name);
        DECLARE_SIMPLE_PROPERTY(FString, FStrProperty, Str);
        DECLARE_SIMPLE_PROPERTY(uint16, FUInt16Property, UInt16);
        DECLARE_SIMPLE_PROPERTY(uint32, FUInt32Property, UInt32);
        DECLARE_SIMPLE_PROPERTY(uint64, FUInt64Property, UInt64);

        DECLARE_WRAPPER_PROPERTY(TScriptInterface<TValue>, FInterfaceProperty, Interface, true, StaticClassWrapper<typename TValue::UClassType>);
        DECLARE_WRAPPER_PROPERTY(TSoftClassPtr<TValue>, FSoftClassProperty, SoftClass, false, StaticClassWrapper<TValue>);
        DECLARE_WRAPPER_PROPERTY(TSoftObjectPtr<TValue>, FSoftObjectProperty, SoftObject, false, StaticClassWrapper<TValue>);
        DECLARE_WRAPPER_PROPERTY(TWeakObjectPtr<TValue>, FWeakObjectProperty, WeakObject, false, StaticClassWrapper<TValue>);
        PRAGMA_DISABLE_DEPRECATION_WARNINGS
        DECLARE_WRAPPER_PROPERTY(TLazyObjectPtr<TValue>, FLazyObjectProperty, LazyObject, false, StaticClassWrapper<TValue>);
        PRAGMA_ENABLE_DEPRECATION_WARNINGS

        /* bool property. It does not fit into DECLARE_SIMPLE_PROPERTY */
        template <>
        struct TPropertyFactory<bool>
        {
            static constexpr bool IsSupportedByUnreal = true;
            static constexpr bool ContainsObjectReference = false;
            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName)
            {
                new FBoolProperty(COMMON_PROPERTY_PARAMS(Bool, sizeof(bool), 0, nullptr));
            }
        };

        /* UObject pointer */
        template <typename TValue>
        struct TPropertyFactory<TValue*, typename TEnableIf<TValueTypeTraits<TValue>::IsClass>::Type>
        {
            static constexpr bool IsSupportedByUnreal = true;
            static constexpr bool ContainsObjectReference = true;

            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName)
            {
                DECLARE_WRAPPER_PROPERTY_INNER(FObjectProperty, Object, StaticClassWrapper<TValue>);
            }
        };

        /* TObjectPtr<> pointer */
        template <typename TValue>
        struct TPropertyFactory<TObjectPtr<TValue>, typename TEnableIf<TValueTypeTraits<TValue>::IsClass>::Type>
        {
            static constexpr bool IsSupportedByUnreal = true;
            static constexpr bool ContainsObjectReference = true;

            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName)
            {
                DECLARE_WRAPPER_PROPERTY_INNER(FObjectProperty, Object, StaticClassWrapper<TValue>);
            }
        };

        /* UStruct value */
        template <typename TValue>
        struct TPropertyFactory<TValue, typename TEnableIf<TValueTypeTraits<TValue>::IsStruct>::Type>
        {
            static constexpr bool IsSupportedByUnreal = true;
            static constexpr bool ContainsObjectReference = true; // assume true, we cannot easily check this in compile time

            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName)
            {
                DECLARE_WRAPPER_PROPERTY_INNER(FStructProperty, Struct, StaticStructWrapper<TValue>);
            }
        };

        /* TArray<> */
        template <typename TValue>
        struct TPropertyFactory<TArray<TValue>>
        {
            static constexpr bool IsSupportedByUnreal = true;
            static constexpr bool ContainsObjectReference = TPropertyFactory<TValue>::ContainsObjectReference;

            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName)
            {
                if (ContainsObjectReference)
                {
                    auto Prop = new FArrayProperty(COMMON_PROPERTY_PARAMS(Array, FieldOffset, EArrayPropertyFlags::None));
                    TPropertyFactory<TValue>::AddProperty(Prop, FieldOffset, FName(DebugName.ToString() + TEXT("_Value")));
                }
            }
        };

        /* TSet<> */
        template <typename TValue>
        struct TPropertyFactory<TSet<TValue>>
        {
            static constexpr bool IsSupportedByUnreal = true;
            static constexpr bool ContainsObjectReference = TPropertyFactory<TValue>::ContainsObjectReference;

            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName)
            {
                if (ContainsObjectReference)
                {
                    auto Prop = new FSetProperty(COMMON_PROPERTY_PARAMS(Set, FieldOffset));
                    TPropertyFactory<TValue>::AddProperty(Prop, FieldOffset, FName(DebugName.ToString() + TEXT("_Value")));
                }
            }
        };

        /* TMap<,> */
        template <typename TKey, typename TValue>
        struct TPropertyFactory<TMap<TKey, TValue>>
        {
            static constexpr bool IsSupportedByUnreal = true;
            static constexpr bool ContainsObjectReference = TPropertyFactory<TKey>::ContainsObjectReference || TPropertyFactory<TValue>::ContainsObjectReference;

            static void AddProperty(FFieldVariant Scope, uint16 FieldOffset, const FName& DebugName)
            {
                // if either TKey or TValue has references, then both of them MUST be supported
                // 
                // if your code triggers this assert, and you are absolutely sure that you need exactly this type,
                // then change your property to have _NF suffix and provide field manually
                static_assert(!ContainsObjectReference || TPropertyFactory<TKey>::IsSupportedByUnreal, "Unsupported Key Type");
                static_assert(!ContainsObjectReference || TPropertyFactory<TValue>::IsSupportedByUnreal, "Unsupported Value Type");

                if (ContainsObjectReference)
                {
                    auto Prop = new FMapProperty(COMMON_PROPERTY_PARAMS(Map, FieldOffset, EMapPropertyFlags::None));
                    TPropertyFactory<TKey>::AddProperty(Prop, 0, FName(DebugName.ToString() + TEXT("_Key")));
                    TPropertyFactory<TValue>::AddProperty(Prop, 1, FName(DebugName.ToString() + TEXT("_Value")));
                }
            }
        };

#undef DECLARE_SIMPLE_PROPERTY
#undef DECLARE_SIMPLE_PROPERTY_INNER
#undef DECLARE_WRAPPER_PROPERTY
#undef DECLARE_WRAPPER_PROPERTY_INNER
#undef COMMON_PROPERTY_PARAMS

    }

}
