extern unsigned char fake_sum[20];
#define mbedtls_sha1_ret(p,n,o) (memcpy(o, fake_sum, 20), 0)
