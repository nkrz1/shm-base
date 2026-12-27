#include "stdafx.h"
#include "shm.h"

extern "C" {

    VOID UnloadDriver( PDRIVER_OBJECT DriverObject ) {
        UNREFERENCED_PARAMETER( DriverObject );

        // stop the worker before the view is unmapped or unload leaks a mapped view
        shm::request_stop();
        shm::wait_worker();
        shm::unmap_section();
        shm::close_section();
    }

    NTSTATUS DriverInitialize( PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath ) {
        UNREFERENCED_PARAMETER( RegistryPath );

        global::helper::driver_object = DriverObject;

        if ( !shm::create_section() ) return STATUS_UNSUCCESSFUL;

        if ( !shm::map_section() ) {
            shm::close_section();
            return STATUS_UNSUCCESSFUL;
        }

        shm::zero_block();
        shm::start_worker();
        DriverObject->DriverUnload = UnloadDriver;
        return STATUS_SUCCESS;
    }

    NTSTATUS DriverEntry( PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath ) {
        return DriverInitialize( DriverObject, RegistryPath );
    }

}
