#pragma once

#define SHM_NAME       L"\\BaseNamedObjects\\shm-base"
#define SHM_USER_NAME  "shm-base"

#define SHM_MAX_DATA 0x400

typedef struct _SHM_BLOCK {
    volatile LONG stop;
    volatile LONG request;
    volatile LONG response;
    volatile ULONG command;
    volatile ULONG status;
    volatile ULONG size;
    UCHAR data[ SHM_MAX_DATA ];
} SHM_BLOCK, *PSHM_BLOCK;
