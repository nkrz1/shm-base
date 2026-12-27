#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#include <string.h>
#include "../common/shm_ipc.h"

typedef NTSTATUS( NTAPI* nt_open_section_t )( PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES );

static HANDLE open_section() {
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES oa;
    HANDLE section = nullptr;

    // the driver creates the section in \BaseNamedObjects with a null dacl
    HMODULE ntdll = GetModuleHandleA( "ntdll.dll" );
    nt_open_section_t nt_open_section = ( nt_open_section_t )GetProcAddress( ntdll, "NtOpenSection" );
    if ( !nt_open_section ) return nullptr;

    RtlInitUnicodeString( &name, SHM_NAME );
    InitializeObjectAttributes( &oa, &name, OBJ_CASE_INSENSITIVE, nullptr, nullptr );

    NTSTATUS status = nt_open_section( &section, SECTION_MAP_READ | SECTION_MAP_WRITE, &oa );
    if ( status < 0 ) {
        SetLastError( RtlNtStatusToDosError( status ) );
        return nullptr;
    }

    return section;
}

static double elapsed_us( LARGE_INTEGER start, LARGE_INTEGER end ) {
    LARGE_INTEGER freq = {};
    QueryPerformanceFrequency( &freq );
    return ( double )( end.QuadPart - start.QuadPart ) * 1000000.0 / ( double )freq.QuadPart;
}

static SHM_BLOCK* map_section( HANDLE section ) {
    return ( SHM_BLOCK* )MapViewOfFile( section, FILE_MAP_ALL_ACCESS, 0, 0, sizeof( SHM_BLOCK ) );
}

static LONG shm_send( SHM_BLOCK* block, ULONG command, const void* data, ULONG size ) {
    if ( size > SHM_MAX_DATA ) size = SHM_MAX_DATA;

    block->command = command;
    block->size = size;
    block->status = 0;
    if ( data && size ) memcpy( block->data, data, size );

    block->request = block->request + 1;
    return block->request;
}

static bool shm_wait( SHM_BLOCK* block, LONG seq ) {
    DWORD start = GetTickCount();

    while ( block->response != seq ) {
        if ( GetTickCount() - start > 2000 ) return false;
        YieldProcessor();
    }
    return true;
}

static void print_echo( SHM_BLOCK* block ) {
    if ( block->status == 1 )
        printf( "[+] shm echo = %s (%lu bytes)\n", ( char* )block->data, block->size );
    else
        printf( "[-] shm call returned status %lu\n", block->status );
}

int main() {
    HANDLE section = open_section();
    if ( !section ) {
        printf( "[-] open shm %s failed (%lu) - load the driver first\n", SHM_USER_NAME, GetLastError() );
        return 1;
    }

    SHM_BLOCK* block = map_section( section );
    if ( !block ) {
        printf( "[-] map shm failed (%lu)\n", GetLastError() );
        CloseHandle( section );
        return 1;
    }

    const char* message = "hello from usermode";
    LARGE_INTEGER start = {};
    LARGE_INTEGER end = {};

    QueryPerformanceCounter( &start );
    LONG seq = shm_send( block, 1, message, ( ULONG )strlen( message ) + 1 );

    if ( shm_wait( block, seq ) ) {
        QueryPerformanceCounter( &end );
        print_echo( block );
        printf( "[+] shm round trip = %.1f us\n", elapsed_us( start, end ) );
    } else
        printf( "[-] shm call timeout\n" );

    UnmapViewOfFile( block );
    CloseHandle( section );
    return 0;
}
