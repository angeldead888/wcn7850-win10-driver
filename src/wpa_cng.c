/* CNG primitives of wpa.c: the same code in the driver (cng.lib) and in the model tests (bcrypt.lib).
   PASSIVE_LEVEL only. */
#ifdef _KERNEL_MODE
#include <ntifs.h>
#else
#include <windows.h>
#pragma comment(lib, "bcrypt.lib")
#endif
#include <bcrypt.h>
#include "wpa.h"

int WcnHmacSha1(const uint8_t *key, size_t key_bytes, const uint8_t *data, size_t bytes, uint8_t out[20])
{
    return BCryptHash(BCRYPT_HMAC_SHA1_ALG_HANDLE, (PUCHAR)key, (ULONG)key_bytes, (PUCHAR)data, (ULONG)bytes,
                      out, 20) >= 0;
}

int WcnAesBlock(const uint8_t key[16], int encrypt, const uint8_t in[16], uint8_t out[16])
{
    BCRYPT_KEY_HANDLE handle;
    ULONG done = 0;
    NTSTATUS status = BCryptGenerateSymmetricKey(BCRYPT_AES_ECB_ALG_HANDLE, &handle, NULL, 0, (PUCHAR)key, 16, 0);
    if (status < 0) return 0;
    status = encrypt ? BCryptEncrypt(handle, (PUCHAR)in, 16, NULL, NULL, 0, out, 16, &done, 0)
                     : BCryptDecrypt(handle, (PUCHAR)in, 16, NULL, NULL, 0, out, 16, &done, 0);
    BCryptDestroyKey(handle);
    return status >= 0 && done == 16;
}

int WcnRandom(uint8_t *out, size_t bytes)
{
    return BCryptGenRandom(NULL, out, (ULONG)bytes, BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
}
