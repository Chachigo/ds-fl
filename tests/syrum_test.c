#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"
#include "export.h"
#include "mixer.h"
#include "project.h"
#include "syrum/presets.h"
#include "syrum/synth.h"

void syrum_lock(void) {}
void syrum_unlock(void) {}

static void ext_on(int key, int vel) { syrum_note_on(key, vel); }
static void ext_off(int key) { syrum_note_off(key); }
static void ext_all_off(void) { syrum_all_off(); }
static void ext_render(int16_t *lr, uint32_t n) { syrum_render(lr, (int)n); }
static int ext_busy(void) { return 1; }
static void ext_reset(void)
{
    syrum_kill();
    syrum_clear_fx();
}
static const MixExt k_ext = { ext_on, ext_off, ext_all_off, ext_render, ext_busy, ext_reset };

static int fails;
static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fails++;
}

static Mixer s_m;
static Project s_p, s_q;

static double rms_of(Project *p, uint32_t frames)
{
    Transport t;
    transport_start(&t);
    mixer_stop_all(&s_m);
    mixer_start_transport(&s_m);
    static int16_t buf[2048 * 2];
    double acc = 0;
    uint32_t done = 0;
    while (done < frames) {
        uint32_t n = frames - done < 2048 ? frames - done : 2048;
        mixer_render(&s_m, p, &t, buf, n);
        for (uint32_t i = 0; i < n * 2; i++) acc += (double)buf[i] * buf[i];
        done += n;
    }
    return sqrt(acc / (frames * 2.0));
}

static double wav_rms(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 44, SEEK_SET);
    double acc = 0;
    long n = 0;
    int16_t s;
    while (fread(&s, 2, 1, f) == 1) {
        acc += (double)s * s;
        n++;
    }
    fclose(f);
    return n ? sqrt(acc / n) : 0;
}

int main(void)
{
    const uint32_t rate = 32768;
    check(syrum_init((int)rate, 1), "engine starts");
    check(syrum_preset_count() > 10, "factory presets are there");

    engine_default_project(&s_p);
    for (int c = 0; c < s_p.numChannels; c++) s_p.ch[c].mute = 1;
    int ch = s_p.numChannels++;
    engine_init_channel(&s_p.ch[ch], ch);
    s_p.ch[ch].type = CH_SYRUM;
    snprintf(s_p.ch[ch].name, DSFL_NAME_MAX, "Syrum");
    for (int pt = 0; pt < DSFL_PATTERNS; pt++) engine_clear_channel(&s_p, pt, ch);
    for (int st = 0; st < 16; st += 4) s_p.pat[s_p.curPat].steps[ch][st].on = 1;
    SyrPatch patch;
    syrum_preset_get(0, &patch);
    memcpy(s_p.syrum, &patch, sizeof(patch));
    syrum_load(&patch);
    engine_rebuild_cache(&s_p);
    check(mixer_ext_channel(&s_p) == ch, "mixer finds the Syrum channel");

    mixer_init(&s_m, rate);
    g_mixExt = &k_ext;
    g_mixExtOwner = &s_m;
    double on = rms_of(&s_p, rate * 2);
    printf("     level with Syrum steps: %.0f\n", on);
    check(on > 300, "Syrum steps are heard through the mixer");

    s_p.ch[ch].mute = 1;
    double muted = rms_of(&s_p, rate * 2);
    check(muted < 5, "muting the Syrum channel silences it");
    s_p.ch[ch].mute = 0;

    g_mixExtOwner = NULL;
    double off = rms_of(&s_p, rate);
    check(off < 5, "a mixer that doesn't own Syrum stays silent");
    g_mixExtOwner = &s_m;

    const char *wav = "/tmp/syrum_test_export.wav";
    char err[64];
    remove(wav);
    int ok = export_wav(&s_p, &s_m, wav, 0, NULL, NULL, err, sizeof(err));
    check(ok, "pattern export writes a WAV");
    double ex = wav_rms(wav);
    printf("     exported level: %.0f\n", ex);
    check(ex > 300, "Syrum is in the exported WAV");
    check(g_mixExtOwner == &s_m, "export hands Syrum back to the live mixer");

    int16_t *bounce = NULL;
    int pats[1] = { s_p.curPat };
    uint32_t seg[1];
    uint32_t n = bounce_render(&s_p, &s_m, ch, pats, 1, &bounce, seg, NULL, NULL, err, sizeof(err));
    double b = 0;
    for (uint32_t i = 0; i < n; i++) b += (double)bounce[i] * bounce[i];
    b = n ? sqrt(b / n) : 0;
    printf("     rendered-to-audio level: %.0f\n", b);
    check(n > 0 && b > 300, "Render to audio captures Syrum");
    free(bounce);

    s_p.ch[ch].mute = 0;
    rms_of(&s_p, rate / 2);
    syrum_note_on(60, 120);
    s_p.ch[ch].type = CH_SAMPLER;
    double gone = rms_of(&s_p, rate / 2);
    check(syrum_voices() == 0, "deleting the Syrum channel stops its notes");
    s_p.ch[ch].type = CH_SYRUM;
    syrum_load(&patch);
    double back = rms_of(&s_p, rate / 4);
    (void)gone;
    check(back < 20000, "a new Syrum doesn't inherit stuck notes");

    static uint8_t buf[PROJECT_MAX_SIZE];
    uint32_t len = project_serialize(&s_p, buf, sizeof(buf));
    FILE *f = fopen("/tmp/syrum_test.dsfl", "wb");
    fwrite(buf, 1, len, f);
    fclose(f);
    check(project_load(&s_q, "/tmp/syrum_test.dsfl") == PRJ_OK, "project with Syrum saves and loads");
    check(!memcmp(s_q.syrum, s_p.syrum, DSFL_SYR_BYTES), "the Syrum patch survives save and load");
    check(s_q.ch[ch].type == CH_SYRUM, "the channel is still Syrum after loading");

    printf(fails ? "%d FAILED\n" : "all Syrum tests passed\n", fails);
    return fails ? 1 : 0;
}
