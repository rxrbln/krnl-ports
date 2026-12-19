// SPDX-License-Identifier: GPL-2.0-only
// The offline game still links STK's online menus and script bindings.
// Some callers assume success even on API failure. Never return to them
// when the backend is absent. Keep this object out of networked builds.
#include <stdio.h>
#include <stdlib.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

static _Noreturn void unavailable(void)
{
    fputs("SuperTuxKart: OpenSSL is unavailable in this offline build\n", stderr);
    abort();
}

// x86_64 SysV ignores unused arguments. Bind only the missing entry points,
// preserving their declared types. Unexpected new dependencies fail to link.
#define UNAVAILABLE(api) extern __typeof__(api) api __attribute__((alias("unavailable")))
UNAVAILABLE(BIO_ctrl);
UNAVAILABLE(BIO_f_base64);
UNAVAILABLE(BIO_free_all);
UNAVAILABLE(BIO_new);
UNAVAILABLE(BIO_new_mem_buf);
UNAVAILABLE(BIO_push);
UNAVAILABLE(BIO_read);
UNAVAILABLE(BIO_s_mem);
UNAVAILABLE(BIO_set_flags);
UNAVAILABLE(BIO_write);
UNAVAILABLE(EVP_CIPHER_CTX_ctrl);
UNAVAILABLE(EVP_CIPHER_CTX_free);
UNAVAILABLE(EVP_CIPHER_CTX_new);
UNAVAILABLE(EVP_CIPHER_CTX_reset);
UNAVAILABLE(EVP_DecryptFinal_ex);
UNAVAILABLE(EVP_DecryptInit_ex);
UNAVAILABLE(EVP_DecryptUpdate);
UNAVAILABLE(EVP_EncryptFinal_ex);
UNAVAILABLE(EVP_EncryptInit_ex);
UNAVAILABLE(EVP_EncryptUpdate);
UNAVAILABLE(EVP_aes_128_gcm);
UNAVAILABLE(RAND_bytes);
UNAVAILABLE(SHA256_Final);
UNAVAILABLE(SHA256_Init);
UNAVAILABLE(SHA256_Update);
