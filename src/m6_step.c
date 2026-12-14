#include "m6_step.h"

unsigned WcnLinkWindow(int found, uint32_t raw)
{
    return found && raw >= 60 && raw <= 2400 ? raw : WcnM6UpMs / 1000;
}

uint64_t WcnLoadAdd(uint64_t total, uint64_t delta)
{
    return UINT64_MAX - total < delta ? UINT64_MAX : total + delta;
}

void WcnLoadTcl(WcnLoad *l, unsigned head, unsigned tail, unsigned words, unsigned stride)
{
    unsigned used;
    if (!stride || head >= words || tail >= words || words % stride || head % stride || tail % stride) {
        l->tcl_bad = 1;
        return;
    }
    used = (head >= tail ? head - tail : words - (tail - head)) / stride;
    if (used > l->tcl_max) l->tcl_max = used;
}

void WcnLoadCredit(WcnLoad *l, unsigned remaining, int missing, uint64_t now)
{
    if (!l->credit_seen || remaining < l->credit_min) l->credit_min = remaining;
    l->credit_seen = 1;
    if (l->waiting && !l->counted && now - l->waiting_since > 1000) {
        l->long_waits = WcnLoadAdd(l->long_waits, 1);
        l->counted = 1;
    }
    if (missing && !l->waiting) {
        l->waiting_since = now;
        l->counted = 0;
    }
    l->waiting = missing != 0;
}

int WcnLoadDue(WcnLoad *l, uint64_t elapsed_ms)
{
    uint64_t minute = elapsed_ms / 60000;
    if (minute <= l->minute) return 0;
    l->minute = minute;
    return 1;
}

void WcnM6TxDone(WcnM6 *m, unsigned message, int ok, uint64_t now)
{
    if (message == 2) {
        if (ok) ++m->m2_ok;
        else ++m->m2_bad;
    } else if (message == 4) {
        if (!ok) ++m->m4_bad;
        else if (!m->m4_ok++) {
            m->m4_ms = now;
            m->key = WcnM6KeyPtk;
        }
    }
}

int WcnM6KeyToSend(const WcnM6 *m)
{
    return !m->failed && (m->key == WcnM6KeyPtk || m->key == WcnM6KeyGtk || m->key == WcnM6KeyAuthorize);
}

void WcnM6KeySent(WcnM6 *m, uint64_t now)
{
    if (m->key == WcnM6KeyPtk || m->key == WcnM6KeyGtk) m->key_ms = now;
    else if (m->key == WcnM6KeyAuthorize) m->keys_ms = now;
    else return;
    ++m->key;
}

void WcnM6KeyDone(WcnM6 *m, uint32_t status, uint64_t now)
{
    if (m->key != WcnM6KeyPtkWait && m->key != WcnM6KeyGtkWait) {
        m->failed = "KeyEventUnexpected";
    } else if (status) {
        m->failed = m->key == WcnM6KeyPtkWait ? "PtkRefused" : "GtkRefused";
    } else {
        if (m->key == WcnM6KeyGtkWait) m->gtk_ms = now;
        ++m->key;
    }
}

void WcnM6Eapol(WcnM6 *m, unsigned message, int accepted)
{
    if (message == 1) {
        if (accepted) ++m->m1;
        else ++m->m1_refused;
    } else if (message == 3) {
        ++m->m3;
    }
}

void WcnM6GroupTaken(WcnM6 *m)
{
    ++m->group1;
    m->g1_open = 1;
}

void WcnM6GroupKeyed(WcnM6 *m, uint64_t now)
{
    m->g1_open = 0;
    m->gtk_ms = now;                     /* frames of before the key may still be in the ring: WcnM6KeySettleMs */
}

int WcnM6BadDecrypt(const WcnM6 *m, unsigned status, uint64_t now)
{
    return status > 1 && !m->g1_open && m->key > WcnM6KeyGtkWait && now >= m->gtk_ms + WcnM6KeySettleMs;
}

int WcnM6Late(const WcnM6 *m, uint64_t now)
{
    return m->m2_sent && !m->m3_good && now >= m->m2_ms + WcnM6WaitM3Ms;
}

const char *WcnM6Stop(const WcnM6 *m, int deauth, uint64_t now)
{
    if (m->failed) return m->failed;
    if (deauth) {
        if (!m->m1) return "DeauthBeforeM1";
        if (!m->m3) return m->m2_ok ? "M2Rejected" : "M2NotSent";
        if (!m->m4_ok) return "DeauthBeforeM4";
        return m->key == WcnM6KeyUp ? "DeauthAfterKeys" : "DeauthAfterM4";
    }
    if (!m->m2_sent) return now >= m->up_ms + WcnM6WaitM1Ms ? "NoM1" : NULL;   /* 0.7.0.64 (CR9): until M2 */
    if (m->m4_bad) return "M4TxFailed";
    if (!m->m3_good)
        return WcnM6Late(m, now) && now >= m->m2_ms + WcnM6WaitM3Ms + WcnM6WaitDeauthMs ?
                   (m->m2_ok ? "NoM3" : "M2NotSent") : NULL;
    if ((m->key == WcnM6KeyPtkWait || m->key == WcnM6KeyGtkWait) && now >= m->key_ms + WcnM6KeyEventMs)
        return m->key == WcnM6KeyPtkWait ? "NoPtkEvent" : "NoGtkEvent";
    if (m->key != WcnM6KeyUp || now < m->keys_ms ||
        now - m->keys_ms < (uint64_t)WcnLinkWindow(1, m->link_window_sec) * 1000) return NULL;
    return m->group_up || m->unicast_up ? "KeysOk" : "NoFrames";
}
