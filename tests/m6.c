/* M6 step 0 model test: the vectors of IEEE 802.11 Annex J (passphrase, PRF, pairwise keys) and RFC 3394, the RSN
   element, and the 4-way and group handshakes against a model of the access point. All keys here are made up. */
#include <windows.h>
#include <bcrypt.h>
#include "../src/wpa.h"
#include <stdio.h>
#include <string.h>

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static void Hex(const char *s, uint8_t *out)
{
    unsigned v;
    for (; s[0] && s[1]; s += 2) { sscanf(s, "%2x", &v); *out++ = (uint8_t)v; }
}

/* ---- vectors ---- */

static void Psk(const char *pass, const char *ssid, const char *want)
{
    uint8_t a[32], b[32];
    Hex(want, b);
    CHECK(BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA1_ALG_HANDLE, (PUCHAR)pass, (ULONG)strlen(pass), (PUCHAR)ssid,
                                (ULONG)strlen(ssid), 4096, a, 32, 0) == 0);
    CHECK(!memcmp(a, b, 32));
}

static void Prf(const uint8_t *key, size_t key_bytes, const uint8_t *data, size_t bytes, const char *want)
{
    uint8_t a[64], b[64];
    static const size_t sizes[] = {16, 24, 32, 48, 64};
    Hex(want, b);
    for (unsigned i = 0; i < 5; ++i) {
        memset(a, 0xEE, sizeof(a));
        CHECK(WcnWpaPrf(key, key_bytes, "prefix", data, bytes, a, sizes[i]));
        CHECK(!memcmp(a, b, sizes[i]));
        CHECK(sizes[i] == 64 || a[sizes[i]] == 0xEE);
    }
}

static void TestVectors(void)
{
    uint8_t k[32], d[64], p[64], an[32], sn[32], want[64];
    static const uint8_t aa[6] = {0xa0, 0xa1, 0xa1, 0xa3, 0xa4, 0xa5}, spa[6] = {0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb5};
    /* Annex J.4 */
    Psk("password", "IEEE", "f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e");
    Psk("ThisIsAPassword", "ThisIsASSID", "0dc0d6eb90555ed6419756b9a15ec3e3209b63df707dd508d14581f8982721af");
    Psk("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "ZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZ",
        "becb93866bb8c3832cb777c2f559807c8c59afcb6eae734885001300a981cc62");
    /* Annex J.3 */
    memset(k, 0x0b, 20);
    Prf(k, 20, (const uint8_t *)"Hi There", 8,
        "bcd4c650b30b9684951829e0d75f9d54b862175ed9f00606e17d8da35402ffee"
        "75df78c3d31e0f889f012120c0862beb67753e7439ae242edb8373698356cf5a");
    Prf((const uint8_t *)"Jefe", 4, (const uint8_t *)"what do ya want for nothing?", 28,
        "51f4de5b33f249adf81aeb713a3c20f4fe631446fabdfa58244759ae58ef9009"
        "a99abf4eac2ca5fa87e692c440eb40023e7babb206d61de7b92f41529092b8fc");
    memset(k, 0xaa, 20);
    memset(d, 0xdd, 50);
    Prf(k, 20, d, 50,
        "e1ac546ec4cb636f9976487be5c86be17a0252ca5d8d8df12cfb0473525249ce"
        "9dd8d177ead710bc9b590547239107aef7b4abd43d87f0a68f1cbd9e2b6f7607");
    /* Annex J.7.1, CCMP */
    Hex("0dc0d6eb90555ed6419756b9a15ec3e3209b63df707dd508d14581f8982721af", k);
    Hex("c0c1c2c3c4c5c6c7c8c9d0d1d2d3d4d5d6d7d8d9dadbdcdddedfe0e1e2e3e4e5", sn);
    Hex("e0e1e2e3e4e5e6e7e8e9f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff000102030405", an);
    Hex("379f9852d0199236b94e407ce4c00ec847c9edc01c2c6e5b4910caddfb3e51a7b2360c79e9710fdd58bea93deaf06599", want);
    CHECK(WcnWpaPtk(k, aa, spa, an, sn, p));
    CHECK(!memcmp(p, want, WcnPtkBytes));
    /* both orders of the pairs are the same */
    CHECK(WcnWpaPtk(k, spa, aa, sn, an, p) && !memcmp(p, want, WcnPtkBytes));
    /* FIPS-197 C.1 */
    Hex("000102030405060708090a0b0c0d0e0f", k);
    Hex("00112233445566778899aabbccddeeff", d);
    Hex("69c4e0d86a7b0430d8cdb78070b4c55a", want);
    CHECK(WcnAesBlock(k, 1, d, p) && !memcmp(p, want, 16));
    CHECK(WcnAesBlock(k, 0, p, p) && !memcmp(p, d, 16));
    /* RFC 3394 4.1 */
    Hex("1fa68b0a8112b447aef34bd8fb5a7b829d3e862371d2cfe5", want);
    CHECK(WcnAesUnwrap(k, want, 24, p) && !memcmp(p, d, 16));
    memcpy(p, want, 24);
    CHECK(WcnAesUnwrap(k, p, 24, p) && !memcmp(p, d, 16));          /* in place */
    for (unsigned i = 0; i < 24; ++i) {                             /* any damage is seen and nothing is left */
        static const uint8_t zero[16] = {0};
        memcpy(p, want, 24);
        p[i] ^= 1;
        memset(d, 0xEE, sizeof(d));
        CHECK(!WcnAesUnwrap(k, p, 24, d) && !memcmp(d, zero, 16));
    }
    CHECK(!WcnAesUnwrap(k, want, 16, p) && !WcnAesUnwrap(k, want, 23, p) && !WcnAesUnwrap(k, want, 0, p));
    memset(p, 1, 8); WcnWipe(p, 8);
    for (unsigned i = 0; i < 8; ++i) CHECK(!p[i]);
}

/* ---- RSN element ---- */

/* WPA2/WPA3 mixed: pairwise CCMP, AKM PSK and SAE, MFPC */
static const uint8_t Mixed[] = {48, 24, 1, 0, 0, 0x0F, 0xAC, 4, 1, 0, 0, 0x0F, 0xAC, 4, 2, 0, 0, 0x0F, 0xAC, 2,
                                0, 0x0F, 0xAC, 8, 0x80, 0};

static void TestRsn(void)
{
    uint8_t own[WcnRsnIeBytes], e[64], copy[64];
    WcnRsnBuild(own);
    CHECK(own[0] == 48 && own[1] == 20 && own[20] == 0 && own[21] == 0);    /* MFPC, MFPR = 0 */
    CHECK(own[13] == 4 && own[19] == 2);
    CHECK(WcnRsnCheck(own, sizeof(own)) == WcnRsnOk);
    CHECK(WcnRsnCheck(Mixed, sizeof(Mixed)) == WcnRsnOk);
    memcpy(e, Mixed, sizeof(Mixed)); e[24] = 0xC0;
    CHECK(WcnRsnCheck(e, sizeof(Mixed)) == WcnRsnPmfRequired);
    memcpy(e, Mixed, sizeof(Mixed)); e[19] = 6;                              /* PSK-SHA256 and SAE only */
    CHECK(WcnRsnCheck(e, sizeof(Mixed)) == WcnRsnNoPsk);
    memcpy(e, own, sizeof(own)); e[7] = 2;                                   /* group TKIP */
    CHECK(WcnRsnCheck(e, sizeof(own)) == WcnRsnNoCcmp);
    memcpy(e, own, sizeof(own)); e[13] = 2;                                  /* pairwise TKIP */
    CHECK(WcnRsnCheck(e, sizeof(own)) == WcnRsnNoCcmp);
    memcpy(e, own, sizeof(own)); e[8] = 0xFF; e[9] = 0xFF;                   /* count far past the end */
    CHECK(WcnRsnCheck(e, sizeof(own)) == WcnRsnMalformed);
    memcpy(e, own, sizeof(own)); e[14] = 2;
    CHECK(WcnRsnCheck(e, sizeof(own)) == WcnRsnMalformed);
    memcpy(e, own, sizeof(own)); e[2] = 2;
    CHECK(WcnRsnCheck(e, sizeof(own)) == WcnRsnMalformed);
    CHECK(WcnRsnCheck(own, sizeof(own) - 1) == WcnRsnMalformed && WcnRsnCheck(NULL, 0) == WcnRsnNone);
    CHECK(WcnRsnCheck(own, 0) == WcnRsnNone);
    for (unsigned n = 0; n <= 18; ++n) {                                     /* cut short at every place */
        memcpy(copy, own, 2 + n);
        copy[1] = (uint8_t)n;
        CHECK(n == 18 ? WcnRsnCheck(copy, 2 + n) == WcnRsnOk : WcnRsnCheck(copy, 2 + n) != WcnRsnOk);
    }
}

/* ---- model of the access point ---- */

static const uint8_t Ap[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02}, Sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
static uint8_t Pmk[32], ANonce[32], SNonce[32], Ptk[48], Gtk[16];
static unsigned GtkIndex;
static uint64_t Counter;
static uint8_t Rsc[8];
static WcnWpa W;
static uint8_t Frame[800], Out[WcnWpaReplyMax];
static size_t FrameBytes;
static WcnWpaResult R;

static void Put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

static void Wrap(const uint8_t kek[16], uint8_t *data, size_t bytes)      /* data has room for 8 more */
{
    uint8_t a[8], b[16];
    size_t n = bytes / 8;
    memset(a, 0xA6, 8);
    memmove(data + 8, data, bytes);
    for (unsigned j = 0; j < 6; ++j)
        for (size_t i = 1; i <= n; ++i) {
            memcpy(b, a, 8);
            memcpy(b + 8, data + 8 * i, 8);
            WcnAesBlock(kek, 1, b, b);
            b[7] ^= (uint8_t)(n * j + i);
            memcpy(a, b, 8);
            memcpy(data + 8 * i, b + 8, 8);
        }
    memcpy(data, a, 8);
}

static void Sign(void)
{
    uint8_t digest[20];
    uint8_t *k = Frame + 14;
    memset(k + WcnKeyMic, 0, 16);
    WcnHmacSha1(Ptk, 16, k, FrameBytes - 14, digest);
    memcpy(k + WcnKeyMic, digest, 16);
}

/* data: key data, already padded and wrapped when needed */
static void Key(unsigned info, int nonce, const uint8_t *data, size_t bytes)
{
    uint8_t *k = Frame + 14;
    memset(Frame, 0, sizeof(Frame));
    memcpy(Frame, Sta, 6); memcpy(Frame + 6, Ap, 6); Put16(Frame + 12, 0x888E);
    k[0] = 2; k[1] = 3;
    Put16(k + 2, (unsigned)(95 + bytes));
    k[4] = 2;
    Put16(k + WcnKeyInfo, info);
    Put16(k + WcnKeyLen, info & 8 ? 16 : 0);
    ++Counter;
    for (unsigned i = 0; i < 8; ++i) k[WcnKeyReplay + i] = (uint8_t)(Counter >> (56 - 8 * i));
    if (nonce) memcpy(k + WcnKeyNonce, ANonce, 32);
    memcpy(k + WcnKeyRsc, Rsc, 8);
    Put16(k + WcnKeyDataLen, (unsigned)bytes);
    if (bytes) memcpy(k + WcnKeyHeader, data, bytes);
    FrameBytes = 14 + WcnKeyHeader + bytes;
    if (info & 0x100) Sign();
}

static void M1(void) { Key(0x008A, 1, NULL, 0); }

static size_t GtkKde(uint8_t *p)
{
    p[0] = 0xDD; p[1] = 22; p[2] = 0; p[3] = 0x0F; p[4] = 0xAC; p[5] = 1; p[6] = (uint8_t)GtkIndex; p[7] = 0;
    memcpy(p + 8, Gtk, 16);
    return 24;
}

static size_t Pad(uint8_t *p, size_t n)
{
    if (n % 8 || n < 16) p[n++] = 0xDD;
    while (n % 8 || n < 16) p[n++] = 0;
    return n;
}

static void M3Data(uint8_t *data, size_t n)
{
    n = Pad(data, n);
    Wrap(Ptk + 16, data, n);
    Key(0x13CA, 1, data, n + 8);
}

static void M3(const uint8_t *rsn, size_t rsn_bytes)
{
    uint8_t data[400];
    memcpy(data, rsn, rsn_bytes);
    M3Data(data, rsn_bytes + GtkKde(data + rsn_bytes));
}

static void G1(void)
{
    uint8_t data[100];
    size_t n = Pad(data, GtkKde(data));
    Wrap(Ptk + 16, data, n);
    Key(0x1382, 0, data, n + 8);
}

static void Input(int secured) { WcnWpaInput(&W, Frame, FrameBytes, secured, Out, &R); }

/* what any answer must look like; its counter is the one of the frame being answered */
static void Answer(unsigned info, size_t data_bytes)
{
    const uint8_t *k = Out + 14;
    uint8_t copy[WcnWpaReplyMax], digest[20];
    CHECK(R.reply_bytes == 14 + WcnKeyHeader + data_bytes);
    CHECK(!memcmp(Out, Ap, 6) && !memcmp(Out + 6, Sta, 6) && Out[12] == 0x88 && Out[13] == 0x8E);
    CHECK(k[1] == 3 && (unsigned)(k[2] << 8 | k[3]) == 95 + data_bytes && k[4] == 2);
    CHECK((unsigned)(k[5] << 8 | k[6]) == info && k[7] == 0 && k[8] == 0);
    CHECK(!memcmp(k + WcnKeyReplay, Frame + 14 + WcnKeyReplay, 8));
    CHECK((unsigned)(k[97] << 8 | k[98]) == data_bytes);
    memcpy(copy, Out, sizeof(copy));
    memset(copy + 14 + WcnKeyMic, 0, 16);
    WcnHmacSha1(Ptk, 16, copy + 14, R.reply_bytes - 14, digest);
    CHECK(!memcmp(digest, k + WcnKeyMic, 16));
}

static void TakeM2(void)
{
    uint8_t own[WcnRsnIeBytes];
    CHECK(R.action == WcnWpaSendM2 && R.message == 1 && !R.install_ptk && !R.install_gtk);
    memcpy(SNonce, Out + 14 + WcnKeyNonce, 32);
    WcnWpaPtk(Pmk, Ap, Sta, ANonce, SNonce, Ptk);
    Answer(0x010A, WcnRsnIeBytes);
    WcnRsnBuild(own);
    CHECK(!memcmp(Out + 14 + WcnKeyHeader, own, sizeof(own)));
}

static void Begin(void)
{
    for (unsigned i = 0; i < 32; ++i) { Pmk[i] = (uint8_t)(i * 7 + 1); ANonce[i] = (uint8_t)(i * 11 + 3); }
    for (unsigned i = 0; i < 16; ++i) Gtk[i] = (uint8_t)(i * 5 + 9);
    for (unsigned i = 0; i < 8; ++i) Rsc[i] = (uint8_t)(i < 6 ? 0x21 + i : 0);
    GtkIndex = 1;
    Counter = 0;
    CHECK(WcnWpaStart(&W, Pmk, Ap, Sta, Mixed, sizeof(Mixed)));
}

static void ToM2(void) { Begin(); M1(); Input(0); TakeM2(); }

static void ToKeys(void)
{
    ToM2();
    M3(Mixed, sizeof(Mixed));
    Input(0);
    CHECK(R.action == WcnWpaSendM4 && R.install_ptk && R.install_gtk);
    WcnWpaInstalled(&W, 1, 1);
}

static void Ignored(int reason)
{
    CHECK(R.action == WcnWpaIgnore && R.reason == reason && !R.reply_bytes && !R.install_ptk && !R.install_gtk);
}
static void Fails(int reason)
{
    CHECK(R.action == WcnWpaFail && R.reason == reason && !R.reply_bytes && !R.install_ptk && !R.install_gtk);
}

static int Clean(const void *p, size_t n)
{
    const uint8_t *b = p;
    while (n--) if (*b++) return 0;
    return 1;
}

static void TestHandshake(void)
{
    uint8_t first[32];
    Begin();
    M1(); Input(0); TakeM2();
    memcpy(first, SNonce, 32);
    CHECK(R.mic_ok == -1 && R.rsn_ok == -1 && !R.gtk_bytes);
    CHECK(Clean(W.work, sizeof(W.work)));
    /* M1 again, the answer was lost: the same SNonce */
    M1(); Input(0); TakeM2();
    CHECK(!memcmp(first, SNonce, 32));
    M3(Mixed, sizeof(Mixed)); Input(0);
    CHECK(R.action == WcnWpaSendM4 && R.message == 3 && R.install_ptk && R.install_gtk && R.gtk_index == 1);
    CHECK(R.info == 0x13CA && R.replay_low == 3 && !memcmp(R.gtk_rsc, Rsc, 8));
    CHECK(R.mic_ok == 1 && R.rsn_ok == 1 && R.gtk_bytes == 16);
    CHECK(!memcmp(W.ptk, Ptk, 48) && !memcmp(W.gtk, Gtk, 16) && W.gtk_index == 1);
    Answer(0x030A, 0);
    CHECK(Clean(Out + 14 + WcnKeyNonce, 32));
    CHECK(Clean(W.work, sizeof(W.work)));
    WcnWpaInstalled(&W, 1, 1);
    CHECK(W.installed && Clean(W.gtk, 16));
    /* M4 was lost, M3 again with a newer counter: answer, do not install anything */
    M3(Mixed, sizeof(Mixed)); Input(0);
    CHECK(R.action == WcnWpaSendM4 && !R.install_ptk && !R.install_gtk);
    Answer(0x030A, 0);
    /* the very same frame: replay */
    Input(0); Ignored(WcnWpaReplayed);
    /* an M1 in the clear after the keys */
    M1(); Input(0); Ignored(WcnWpaPlainM1);
    CHECK(W.have_m3);
    /* and between M3 and the installation */
    ToM2(); M3(Mixed, sizeof(Mixed)); Input(0);
    M1(); Input(0); Ignored(WcnWpaPlainM1);
    WcnWpaInstalled(&W, 1, 1);
    CHECK(W.installed);
    WcnWpaClear(&W);
    CHECK(Clean(&W, sizeof(W)));
    M1(); Input(0); Ignored(WcnWpaNotForUs);
}

static void TestRekey(void)
{
    uint8_t old[32];
    ToKeys();
    /* group key */
    memset(Gtk, 0x77, 16); GtkIndex = 2; Rsc[0] = 1;
    G1(); Input(1);
    CHECK(R.action == WcnWpaSendG2 && R.message == 11 && R.install_gtk && !R.install_ptk && R.gtk_index == 2);
    CHECK(!memcmp(W.gtk, Gtk, 16) && R.gtk_rsc[0] == 1);
    Answer(0x0302, 0);
    WcnWpaInstalled(&W, 0, 1);
    G1(); Input(1);                                                  /* the answer was lost */
    CHECK(R.action == WcnWpaSendG2 && !R.install_gtk);
    Input(1); Ignored(WcnWpaReplayed);
    GtkIndex = 1; memset(Gtk, 0x78, 16); G1(); Frame[14 + WcnKeyMic] ^= 1;
    Input(1); Ignored(WcnWpaBadMic); CHECK(R.mic_ok == 0 && R.rsn_ok == -1 && !R.gtk_bytes);
    /* pairwise key: a new ANonce, encrypted */
    memcpy(old, SNonce, 32);
    memset(ANonce, 0x55, 32);
    M1(); Put16(Frame + 14 + WcnKeyInfo, 0x028A); Input(1); TakeM2();
    CHECK(memcmp(old, SNonce, 32));
    M3(Mixed, sizeof(Mixed)); Input(1);
    CHECK(R.action == WcnWpaSendM4 && R.install_ptk && R.install_gtk);
    WcnWpaInstalled(&W, 1, 1);
    /* with the same ANonce: a new SNonce all the same */
    memcpy(old, SNonce, 32);
    M1(); Input(1); TakeM2();
    CHECK(memcmp(old, SNonce, 32));
    /* group message with the old keys' place taken by a 4-way in progress: still the installed ones */
    ToM2(); G1(); Input(1); Ignored(WcnWpaOutOfOrder);
}

static void TestRefusals(void)
{
    uint8_t data[400], other[sizeof(Mixed)];
    size_t n;
    /* M3 before M1 */
    Begin(); M3(Mixed, sizeof(Mixed)); Input(0); Ignored(WcnWpaOutOfOrder);
    /* damaged MIC, and the right frame after it still goes through: the counter was not taken */
    ToM2(); M3(Mixed, sizeof(Mixed)); Frame[14 + WcnKeyMic + 15] ^= 1; Input(0); Ignored(WcnWpaBadMic);
    CHECK(W.bad_mic == 1 && !W.replay_ok);
    Frame[14 + WcnKeyMic + 15] ^= 1; Input(0); CHECK(R.action == WcnWpaSendM4);
    /* every byte of M3 under the MIC */
    ToM2(); M3(Mixed, sizeof(Mixed));
    n = FrameBytes;
    for (size_t i = 14; i < n; ++i) {
        Frame[i] ^= 0x80;
        Input(0);
        CHECK(R.action == WcnWpaIgnore);
        Frame[i] ^= 0x80;
    }
    Input(0); CHECK(R.action == WcnWpaSendM4);
    /* wrong password: the AP never sends M3, a forged one does not pass */
    ToM2(); Ptk[0] ^= 1; M3(Mixed, sizeof(Mixed)); Input(0); Ignored(WcnWpaBadMic);
    /* another ANonce */
    ToM2(); ANonce[0] ^= 1; M3(Mixed, sizeof(Mixed)); Input(0); Ignored(WcnWpaNonceDiffers);
    /* good MIC, wrap with another key */
    ToM2(); Ptk[16] ^= 1; M3(Mixed, sizeof(Mixed)); Input(0); Ignored(WcnWpaBadWrap);
    /* RSN element differs from the beacon */
    memcpy(other, Mixed, sizeof(other)); other[24] ^= 1;
    ToM2(); M3(other, sizeof(other)); Input(0); Fails(WcnWpaRsnDiffers); CHECK(R.mic_ok == 1 && R.rsn_ok == 0);
    ToM2(); n = GtkKde(data); M3Data(data, n); Input(0); Fails(WcnWpaRsnDiffers);
    WcnRsnBuild(data); ToM2(); M3(data, WcnRsnIeBytes); Input(0); Fails(WcnWpaRsnDiffers);
    /* no GTK; GTK of a wrong size; GTK with index 0 */
    ToM2(); memcpy(data, Mixed, sizeof(Mixed)); M3Data(data, sizeof(Mixed)); Input(0); Fails(WcnWpaNoGtk);
    ToM2(); memcpy(data, Mixed, sizeof(Mixed)); n = sizeof(Mixed) + GtkKde(data + sizeof(Mixed));
    memset(data + n, 0, 16); data[sizeof(Mixed) + 1] = 38; M3Data(data, n + 16); Input(0); Fails(WcnWpaBadGtk);
    ToM2(); GtkIndex = 0; M3(Mixed, sizeof(Mixed)); Input(0); Fails(WcnWpaBadGtk);
    ToM2(); memcpy(data, Mixed, sizeof(Mixed)); GtkKde(data + sizeof(Mixed)); data[sizeof(Mixed) + 1] = 4;
    M3Data(data, sizeof(Mixed) + 6); Input(0); Fails(WcnWpaBadGtk);
    /* an element that runs past the end of the key data */
    ToM2(); memcpy(data, Mixed, sizeof(Mixed)); data[26] = 0xDD; data[27] = 0xFF; memset(data + 28, 0, 20);
    M3Data(data, 48); Input(0); Fails(WcnWpaNoGtk);
    /* key length of TKIP */
    ToM2(); M3(Mixed, sizeof(Mixed)); Put16(Frame + 14 + WcnKeyLen, 32); Sign(); Input(0); Fails(WcnWpaBadKeyLen);
    /* M3 not encrypted, without Install, M1 with Install, version 1 and 3, request, WPA descriptor */
    ToM2(); M3(Mixed, sizeof(Mixed)); Put16(Frame + 14 + WcnKeyInfo, 0x03CA); Sign(); Input(0); Ignored(WcnWpaBadInfo);
    Put16(Frame + 14 + WcnKeyInfo, 0x138A); Sign(); Input(0); Ignored(WcnWpaBadInfo);
    Put16(Frame + 14 + WcnKeyInfo, 0x13C9); Sign(); Input(0); Ignored(WcnWpaBadInfo);
    Put16(Frame + 14 + WcnKeyInfo, 0x13CB); Sign(); Input(0); Ignored(WcnWpaBadInfo);
    Put16(Frame + 14 + WcnKeyInfo, 0x1BCA); Sign(); Input(0); Ignored(WcnWpaBadInfo);
    Put16(Frame + 14 + WcnKeyInfo, 0x134A); Sign(); Input(0); Ignored(WcnWpaBadInfo);
    Put16(Frame + 14 + WcnKeyInfo, 0x13CA); Frame[14 + 4] = 254; Sign(); Input(0); Ignored(WcnWpaBadInfo);
    Begin(); M1(); Put16(Frame + 14 + WcnKeyInfo, 0x00CA); Input(0); Ignored(WcnWpaBadInfo);
    /* addresses, other EAPOL types */
    M1(); Frame[0] ^= 1; Input(0); Ignored(WcnWpaNotForUs);
    M1(); Frame[6] ^= 2; Input(0); Ignored(WcnWpaNotForUs);
    M1(); Frame[13] = 0; Input(0); Ignored(WcnWpaNotForUs);
    M1(); Frame[15] = 0; Input(0); Ignored(WcnWpaNotKey);
    /* lengths: cut at every byte, padded, lies in the two length fields */
    M1(); n = FrameBytes;
    for (FrameBytes = 0; FrameBytes < n; ++FrameBytes) { Input(0); CHECK(R.action == WcnWpaIgnore); }
    Put16(Frame + 16, 94); Input(0); Ignored(WcnWpaShort);
    Put16(Frame + 16, 0xFFFF); Input(0); Ignored(WcnWpaShort);
    Put16(Frame + 16, 95); Put16(Frame + 14 + WcnKeyDataLen, 1); Input(0); Ignored(WcnWpaShort);
    Put16(Frame + 14 + WcnKeyDataLen, 0); Frame[14 + WcnKeyHeader] = 0x5A; FrameBytes = n + 6; Input(0);
    CHECK(R.action == WcnWpaSendM2);
    Put16(Frame + 16, WcnEapolMax); FrameBytes = 14 + 4 + WcnEapolMax; Input(0); Ignored(WcnWpaShort);
    /* the AP's element at the start */
    CHECK(!WcnWpaStart(&W, Pmk, Ap, Sta, NULL, 0));
    M1(); Input(0); Ignored(WcnWpaNotForUs);
    /* M1 with a PMKID KDE: accepted */
    Begin(); memset(data, 0, 22); data[0] = 0xDD; data[1] = 20; data[3] = 0x0F; data[4] = 0xAC; data[5] = 4;
    Key(0x008A, 1, data, 22); Input(0); TakeM2();
}

/* Random damage: no crash, no keys. */
static void TestNoise(void)
{
    uint32_t x = 0x1234567;
    for (unsigned i = 0; i < 20000; ++i) {
        if (i % 200 == 0) ToM2();
        if (i & 1) M3(Mixed, sizeof(Mixed)); else M1();
        for (unsigned j = 0; j < 4; ++j) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            Frame[12 + x % (FrameBytes - 12)] ^= (uint8_t)(x >> 24 | 1);
        }
        Input(0);
        CHECK(R.action != WcnWpaFail && R.action != WcnWpaSendM4 && !R.install_ptk);
        if (failed) return;
    }
}

int main(void)
{
    CHECK(WcnCryptoTest());
    CHECK(!strcmp(WcnWpaReasonName(WcnWpaPlainM1), "PlainM1") && !strcmp(WcnWpaReasonName(WcnWpaCrypto), "Crypto"));
    CHECK(!strcmp(WcnWpaReasonName(WcnWpaBadMic), "BadMic") && !strcmp(WcnWpaReasonName(WcnWpaCrypto + 1), "?"));
    TestVectors();
    TestRsn();
    TestHandshake();
    TestRekey();
    TestRefusals();
    TestNoise();
    if (failed) return 1;
    puts("wpa: all checks passed");
    return 0;
}
