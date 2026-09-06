#pragma once

#pragma warning(push)
#pragma warning(disable : 5105)
#pragma warning(disable : 4189)

#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

#pragma warning(pop)

#define MAGIC_ENUM_RANGE_MAX 256

#define WIN32_LEAN_AND_MEAN
#include <ShlObj_core.h>
#include <SimpleIni.h>
#include <Windows.h>

#include <magic_enum/magic_enum.hpp>

#ifdef NDEBUG
    #include <spdlog/sinks/basic_file_sink.h>
#else
    #include <spdlog/sinks/msvc_sink.h>
#endif

using namespace std::literals;

namespace stl {
    using namespace SKSE::stl;

    template <class T>
    void write_thunk_call(std::uintptr_t a_src) {
        SKSE::AllocTrampoline(14);

        auto& trampoline = SKSE::GetTrampoline();
        T::func = trampoline.write_call<5>(a_src, T::thunk);
    }

    template <class F, std::size_t idx, class T>
    void write_vfunc() {
        REL::Relocation<std::uintptr_t> vtbl{F::VTABLE[0]};
        T::func = vtbl.write_vfunc(idx, T::thunk);
    }

    template <std::size_t idx, class T>
    void write_vfunc(REL::VariantID a_id) {
        REL::Relocation<std::uintptr_t> vtbl{a_id};
        T::func = vtbl.write_vfunc(idx, T::thunk);
    }
}

namespace logger = SKSE::log;

namespace util {
    using SKSE::stl::report_and_fail;
}

#define AutoPtr(Type, Name, OffsetSE, OffsetAE) \
    static Type& Name = *reinterpret_cast<Type*>(RELOCATION_ID(OffsetSE, OffsetAE).address())

#define DLLEXPORT __declspec(dllexport)