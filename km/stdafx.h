#pragma once

#include <ntifs.h>
#include <ntddk.h>
#include "../common/shm_ipc.h"

#define ALLOC_TAG 'esab'

extern "C" {
    NTSTATUS DriverEntry( PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath );
}

namespace global {
    namespace helper {
        inline PDRIVER_OBJECT driver_object = nullptr;
    }
}
