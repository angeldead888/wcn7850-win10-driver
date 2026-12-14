/* M6 steps 2 and 3 model test: the outcomes of the 4-way handshake and of the key installation. */
#include <stdio.h>
#include <string.h>
#include "../src/m6_step.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static int Is(const WcnM6 *m, int deauth, uint64_t now, const char *want)
{
    const char *got = WcnM6Stop(m, deauth, now);
    if (want ? got && !strcmp(got, want) : !got) return 1;
    printf("got %s, want %s\n", got ? got : "-", want ? want : "-");
    return 0;
}

int main(void)
{
    WcnM6 m = {0}, n;
    WcnLoad l = {0};
    CHECK(WcnLinkWindow(0, 60) == 330 && WcnLinkWindow(1, 0) == 330);
    CHECK(WcnLinkWindow(1, 59) == 330 && WcnLinkWindow(1, 60) == 60);
    CHECK(WcnLinkWindow(1, 2400) == 2400 && WcnLinkWindow(1, 2401) == 330);
    CHECK(WcnLinkWindow(1, UINT32_MAX) == 330 && WcnLinkWindow(1, 2100) == 2100);
    CHECK(!WcnLoadDue(&l, 59999) && WcnLoadDue(&l, 60000) && !WcnLoadDue(&l, 60001));
    CHECK(WcnLoadDue(&l, 120001) && !WcnLoadDue(&l, 120002));
    l.rx_bytes = WcnLoadAdd(UINT32_MAX, 1472);
    CHECK(l.rx_bytes == (uint64_t)UINT32_MAX + 1472);
    CHECK(WcnLoadAdd(UINT64_MAX - 1, 2) == UINT64_MAX && WcnLoadAdd(UINT64_MAX, 1) == UINT64_MAX);
    WcnLoadTcl(&l, 4, 56, 64, 4);
    WcnLoadTcl(&l, 8, 4, 64, 4);
    CHECK(l.tcl_max == 3 && !l.tcl_bad);
    WcnLoadTcl(&l, 8, 65, 64, 4);
    CHECK(l.tcl_bad && l.tcl_max == 3);
    WcnLoadCredit(&l, 5, 0, 0);
    WcnLoadCredit(&l, 0, 1, 10);
    WcnLoadCredit(&l, 1, 0, 1010);
    CHECK(!l.long_waits && !l.credit_min && l.credit_seen);
    WcnLoadCredit(&l, 0, 1, 1011);
    WcnLoadCredit(&l, 0, 1, 2012);
    WcnLoadCredit(&l, 0, 1, 3012);
    WcnLoadCredit(&l, 4, 0, 3013);
    CHECK(l.long_waits == 1 && !l.waiting);
    WcnLoadCredit(&l, 0, 1, 4011);
    WcnLoadCredit(&l, 2, 0, 5012);
    CHECK(l.long_waits == 2);
    m.up_ms = 1000000;
    CHECK(Is(&m, 0, 1014999, NULL) && Is(&m, 0, 1015000, "NoM1") && Is(&m, 1, 1000001, "DeauthBeforeM1"));
    /* 0.7.0.64 (CR9): a refused M1 is no M1; an accepted one without an M2 sent does not stop the clock of NoM1
       (0.7.0.63: any M1 stopped it, and with no M2 nothing ended the stage) */
    n = m; WcnM6Eapol(&n, 1, 0);
    CHECK(!n.m1 && n.m1_refused == 1 && Is(&n, 0, 1015000, "NoM1") && Is(&n, 1, 1000001, "DeauthBeforeM1"));
    n = m; WcnM6Eapol(&n, 1, 1); WcnM6Eapol(&n, 3, 0);
    CHECK(n.m1 == 1 && n.m3 == 1 && Is(&n, 0, 1014999, NULL) && Is(&n, 0, 1015000, "NoM1"));
    m.m1 = 1; m.m2_sent = 1; m.m2_ms = 1000026;
    CHECK(Is(&m, 0, 1000026, NULL) && !WcnM6Late(&m, 1004025) && WcnM6Late(&m, 1004026));
    /* M2 never confirmed, or refused by the card */
    CHECK(Is(&m, 0, 1006025, NULL) && Is(&m, 0, 1006026, "M2NotSent") && Is(&m, 1, 1004030, "M2NotSent"));
    WcnM6TxDone(&m, 2, 0, 1000030);
    CHECK(m.m2_bad == 1 && !m.m2_ok && Is(&m, 1, 1004030, "M2NotSent") && Is(&m, 0, 1004030, NULL));
    /* M2 sent, the AP does not like it: it ends with a deauth 4.03 s after VDEV_UP, as 0.7.0.44 saw */
    WcnM6TxDone(&m, 2, 1, 1001030);
    CHECK(m.m2_ok == 1 && Is(&m, 0, 1004030, NULL) && Is(&m, 1, 1004033, "M2Rejected"));
    CHECK(Is(&m, 0, 1006026, "NoM3"));
    /* M3 refused here */
    n = m; n.m3 = 1; n.failed = "M3BadMic";
    CHECK(Is(&n, 0, 1000100, "M3BadMic") && Is(&n, 1, 1000100, "M3BadMic"));
    /* an M3 that is neither accepted nor fatal does not stop the clock */
    n = m; n.m3 = 1;
    CHECK(Is(&n, 0, 1006026, "NoM3") && Is(&n, 1, 1003000, "DeauthBeforeM4"));
    /* good */
    m.m3 = m.m3_good = 1; m.m4_sent = 1;
    CHECK(!WcnM6Late(&m, 1005000) && Is(&m, 0, 1030000, NULL) && Is(&m, 1, 1002000, "DeauthBeforeM4"));
    n = m; WcnM6TxDone(&n, 4, 0, 1001040);
    CHECK(n.m4_bad == 1 && Is(&n, 0, 1001041, "M4TxFailed"));
    CHECK(m.key == WcnM6KeyNone && !WcnM6KeyToSend(&m));
    n = m; WcnM6KeyDone(&n, 0, 1001030); CHECK(Is(&n, 0, 1001031, "KeyEventUnexpected"));
    WcnM6KeySent(&m, 1001030); CHECK(m.key == WcnM6KeyNone);
    WcnM6TxDone(&m, 4, 1, 1001040);
    CHECK(m.m4_ok == 1 && m.m4_ms == 1001040 && m.key == WcnM6KeyPtk && WcnM6KeyToSend(&m));
    /* no limit of its own before the send: the driver's 3 s for a credit */
    CHECK(Is(&m, 0, 1011040, NULL) && Is(&m, 1, 1001050, "DeauthAfterM4"));
    n = m; n.failed = "KeyNoCredit"; CHECK(!WcnM6KeyToSend(&n) && Is(&n, 0, 1004040, "KeyNoCredit"));
    /* PTK */
    WcnM6KeySent(&m, 1001050);
    CHECK(m.key == WcnM6KeyPtkWait && !WcnM6KeyToSend(&m) && Is(&m, 0, 1004049, NULL) && Is(&m, 0, 1004050, "NoPtkEvent"));
    n = m; WcnM6KeyDone(&n, 1, 1001060); CHECK(Is(&n, 0, 1001061, "PtkRefused") && !WcnM6KeyToSend(&n));
    /* M3 again: answered, but the keys do not start again (KRACK) */
    m.m3 = m.m3_good = 2; m.m4_sent = 2;
    WcnM6TxDone(&m, 4, 1, 1001055);
    CHECK(m.m4_ok == 2 && m.m4_ms == 1001040 && m.key == WcnM6KeyPtkWait);
    WcnM6KeyDone(&m, 0, 1001060);
    CHECK(m.key == WcnM6KeyGtk && WcnM6KeyToSend(&m) && !m.gtk_ms && Is(&m, 0, 1009000, NULL));
    n = m; WcnM6KeyDone(&n, 0, 1001061); CHECK(Is(&n, 0, 1001061, "KeyEventUnexpected"));
    /* GTK */
    WcnM6KeySent(&m, 1001070);
    CHECK(m.key == WcnM6KeyGtkWait && !WcnM6KeyToSend(&m) && Is(&m, 0, 1004070, "NoGtkEvent"));
    for (unsigned s = 0; s < 8; ++s) CHECK(!WcnM6BadDecrypt(&m, s, 1009000));
    n = m; WcnM6KeyDone(&n, 7, 1001080); CHECK(Is(&n, 0, 1001081, "GtkRefused"));
    WcnM6KeyDone(&m, 0, 1001080);
    CHECK(m.key == WcnM6KeyAuthorize && m.gtk_ms == 1001080 && WcnM6KeyToSend(&m) && !m.keys_ms);
    for (unsigned s = 0; s < 8; ++s)
        CHECK(!WcnM6BadDecrypt(&m, s, 1001279) && WcnM6BadDecrypt(&m, s, 1001280) == (s > 1));
    /* AUTHORIZE: WcnM6UpMs from here */
    WcnM6KeySent(&m, 1001090);
    CHECK(m.key == WcnM6KeyUp && m.keys_ms == 1001090 && !WcnM6KeyToSend(&m) && m.key_ms == 1001070);
    CHECK(Is(&m, 1, 1030000, "DeauthAfterKeys") && Is(&m, 0, 1001089 + WcnM6UpMs, NULL) && Is(&m, 0, 1001090 + WcnM6UpMs, "NoFrames"));
    n = m; n.unicast_up = 5; CHECK(Is(&n, 0, 1001090 + WcnM6UpMs, "KeysOk"));
    n.link_window_sec = 60;
    CHECK(Is(&n, 0, 1061089, NULL) && Is(&n, 0, 1061090, "KeysOk"));
    n.link_window_sec = 2100;
    CHECK(Is(&n, 0, 3101089, NULL) && Is(&n, 0, 3101090, "KeysOk"));
    n.link_window_sec = 2400;
    CHECK(Is(&n, 0, 3401089, NULL) && Is(&n, 0, 3401090, "KeysOk"));
    m.group_up = 1; CHECK(Is(&m, 0, 1001089 + WcnM6UpMs, NULL) && Is(&m, 0, 1001090 + WcnM6UpMs, "KeysOk"));
    /* a group message that was not answered: frames under the new GTK are no reason to stop, a deauth is */
    CHECK(WcnM6BadDecrypt(&m, 3, 1030000));
    /* 0.7.0.64 (CR10): only a new GTK opens the window, its confirmed INSTALL_KEY closes it after WcnM6KeySettleMs
       (0.7.0.63: any group message switched the check off for good) */
    n = m; n.group1 = 5; CHECK(WcnM6BadDecrypt(&n, 3, 1030000));
    n = m; WcnM6GroupTaken(&n);
    CHECK(n.group1 == 1 && n.g1_open && !WcnM6BadDecrypt(&n, 3, 1030000) && Is(&n, 1, 1030000, "DeauthAfterKeys"));
    WcnM6GroupKeyed(&n, 1040000);
    CHECK(!n.g1_open && n.gtk_ms == 1040000 && !WcnM6BadDecrypt(&n, 3, 1040199) && WcnM6BadDecrypt(&n, 3, 1040200));
    CHECK(!WcnM6BadDecrypt(&n, 1, 1050000));
    n = m; n.failed = "BadDecrypt"; CHECK(Is(&n, 1, 1001090 + WcnM6UpMs, "BadDecrypt"));
    n = m; WcnM6KeyDone(&n, 0, 1002000); CHECK(Is(&n, 0, 1002000, "KeyEventUnexpected"));
    WcnM6KeySent(&m, 1002000); CHECK(m.key == WcnM6KeyUp && m.keys_ms == 1001090);
    WcnM6TxDone(&m, 0, 0, 1);
    CHECK(m.m4_bad == 0 && m.m2_bad == 1);
    if (failed) return 1;
    puts("m6st: all checks passed");
    return 0;
}
