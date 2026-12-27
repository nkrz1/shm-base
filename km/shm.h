#pragma once
#include "stdafx.h"

namespace shm {

    inline PSHM_BLOCK g_block = nullptr;
    inline HANDLE g_section = nullptr;
    inline PVOID g_thread_object = nullptr;

    inline bool create_section() {
        UNICODE_STRING name;
        OBJECT_ATTRIBUTES oa;
        LARGE_INTEGER size;
        SECURITY_DESCRIPTOR sd;

        // null dacl lets the usermode client open the section by name
        RtlCreateSecurityDescriptor( &sd, SECURITY_DESCRIPTOR_REVISION );
        RtlSetDaclSecurityDescriptor( &sd, TRUE, nullptr, FALSE );

        RtlInitUnicodeString( &name, SHM_NAME );
        InitializeObjectAttributes( &oa, &name, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, nullptr, &sd );

        size.QuadPart = sizeof( SHM_BLOCK );
        NTSTATUS status = ZwCreateSection( &g_section, SECTION_ALL_ACCESS, &oa, &size, PAGE_READWRITE, SEC_COMMIT, nullptr );
        return NT_SUCCESS( status ) && g_section;
    }

    inline bool map_section() {
        SIZE_T view_size = sizeof( SHM_BLOCK );
        PVOID base = nullptr;

        NTSTATUS status = ZwMapViewOfSection( g_section, ( HANDLE )( LONG_PTR )-1, &base, 0, sizeof( SHM_BLOCK ), nullptr, &view_size, ViewUnmap, 0, PAGE_READWRITE );
        if ( !NT_SUCCESS( status ) || !base ) return false;

        g_block = ( PSHM_BLOCK )base;
        return true;
    }

    inline void zero_block() {
        RtlZeroMemory( g_block, sizeof( SHM_BLOCK ) );
    }

    inline void handle_request( PSHM_BLOCK block ) {
        // demo command: echo data unchanged and mark status ok
        if ( block->command == 1 ) {
            if ( block->size > SHM_MAX_DATA ) block->size = SHM_MAX_DATA;
            block->status = 1;
            return;
        }

        block->status = 0;
    }

    inline void process_request() {
        handle_request( g_block );
        g_block->response = g_block->request;
    }

    inline void worker( PVOID Context ) {
        UNREFERENCED_PARAMETER( Context );

        for ( ;; ) {
            if ( g_block->stop ) break;

            if ( g_block->request != g_block->response )
                process_request();
            else
                YieldProcessor();
        }

        PsTerminateSystemThread( STATUS_SUCCESS );
    }

    inline void start_worker() {
        HANDLE thread_handle = nullptr;
        NTSTATUS status = PsCreateSystemThread( &thread_handle, THREAD_ALL_ACCESS, nullptr, nullptr, nullptr, ( PKSTART_ROUTINE )worker, nullptr );
        if ( !NT_SUCCESS( status ) || !thread_handle ) return;

        ObReferenceObjectByHandle( thread_handle, THREAD_ALL_ACCESS, nullptr, KernelMode, &g_thread_object, nullptr );
        ZwClose( thread_handle );
    }

    inline void request_stop() {
        if ( g_block ) g_block->stop = 1;
    }

    inline void wait_worker() {
        if ( !g_thread_object ) return;
        // wait for the worker before the view is unmapped or it touches freed pages
        KeWaitForSingleObject( g_thread_object, Executive, KernelMode, FALSE, nullptr );
        ObDereferenceObject( g_thread_object );
        g_thread_object = nullptr;
    }

    inline void unmap_section() {
        if ( !g_block ) return;
        ZwUnmapViewOfSection( ( HANDLE )( LONG_PTR )-1, g_block );
        g_block = nullptr;
    }

    inline void close_section() {
        if ( !g_section ) return;
        ZwClose( g_section );
        g_section = nullptr;
    }

}
