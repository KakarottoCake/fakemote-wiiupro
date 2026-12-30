#include <stddef.h>
#include <string.h>
#define MBEDTLS_AES_DECRYPT 0
#define MBEDTLS_AES_ENCRYPT 1
typedef struct { int x; } mbedtls_aes_context;
#define mbedtls_aes_init(a) ((a)->x = 0)
#define mbedtls_aes_free(a) ((void)(a))
#define mbedtls_aes_setkey_dec(a,k,n) ((void)(k), 0)
#define mbedtls_aes_setkey_enc(a,k,n) ((void)(k), 0)
#define mbedtls_aes_crypt_cbc(a,m,n,iv,i,o) ((void)(iv), 0)
