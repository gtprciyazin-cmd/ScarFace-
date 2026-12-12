#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cstdio>
#include <cstring>
#include "features/esp.hpp"
#include "features/aimbot.hpp"

namespace cfg_mgr {

static constexpr char kPath[] = "sf_config.ini";

inline void save(const EspSettings& e, const AimbotSettings& a) {
    FILE* f{};
    if (fopen_s(&f, kPath, "w") || !f) return;

    fprintf(f, "[esp]\n");
    fprintf(f, "enabled=%d\nboxes=%d\nskeleton=%d\nnames=%d\nhealth_bar=%d\n",
            e.enabled, e.boxes, e.skeleton, e.names, e.health_bar);
    fprintf(f, "distance=%d\nenemy_only=%d\narmor_text=%d\nhead_dot=%d\nsnap_lines=%d\n",
            e.distance, e.enemy_only, e.armor_text, e.head_dot, e.snap_lines);
    fprintf(f, "box_col=%.3f,%.3f,%.3f,%.3f\n",
            e.box_color[0], e.box_color[1], e.box_color[2], e.box_color[3]);
    fprintf(f, "skel_col=%.3f,%.3f,%.3f,%.3f\n",
            e.skeleton_color[0], e.skeleton_color[1], e.skeleton_color[2], e.skeleton_color[3]);
    fprintf(f, "text_col=%.3f,%.3f,%.3f,%.3f\n",
            e.text_color[0], e.text_color[1], e.text_color[2], e.text_color[3]);
    fprintf(f, "snap_col=%.3f,%.3f,%.3f,%.3f\n",
            e.snap_color[0], e.snap_color[1], e.snap_color[2], e.snap_color[3]);

    fprintf(f, "[aim]\n");
    fprintf(f, "enabled=%d\nsilent=%d\nrcs=%d\nalways_on=%d\nfov_circle=%d\nhumanize=%d\n",
            a.enabled, a.silent, a.rcs, a.always_on, a.fov_circle, a.humanize);
    fprintf(f, "fov=%.2f\nsmooth=%.2f\nprediction=%.2f\nbone=%d\nkey=%d\n",
            a.fov, a.smooth, a.prediction, a.bone, a.key);

    fclose(f);
    printf("  \033[92m[cfg] Saved -> %s\033[0m\n", kPath);
}

inline void load(EspSettings& e, AimbotSettings& a) {
    FILE* f{};
    if (fopen_s(&f, kPath, "r") || !f) return;

    char line[256], section[64]{};
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        if (len && line[len - 1] == '\n') line[len - 1] = 0;
        if (line[0] == '[') { sscanf_s(line, "[%63[^]]", section, (unsigned)sizeof(section)); continue; }

        char key[64]{}, val[128]{};
        if (sscanf_s(line, "%63[^=]=%127s", key, (unsigned)sizeof(key), val, (unsigned)sizeof(val)) != 2) continue;

        auto iv = [&] { int x = 0; sscanf_s(val, "%d", &x); return x; };
        auto fv = [&] { float x = 0; sscanf_s(val, "%f", &x); return x; };
        auto f4 = [&](float* arr) { sscanf_s(val, "%f,%f,%f,%f", arr, arr+1, arr+2, arr+3); };

        if (!strcmp(section, "esp")) {
            if      (!strcmp(key, "enabled"))    e.enabled    = iv();
            else if (!strcmp(key, "boxes"))      e.boxes      = iv();
            else if (!strcmp(key, "skeleton"))   e.skeleton   = iv();
            else if (!strcmp(key, "names"))      e.names      = iv();
            else if (!strcmp(key, "health_bar")) e.health_bar = iv();
            else if (!strcmp(key, "distance"))   e.distance   = iv();
            else if (!strcmp(key, "enemy_only")) e.enemy_only = iv();
            else if (!strcmp(key, "armor_text")) e.armor_text = iv();
            else if (!strcmp(key, "head_dot"))   e.head_dot   = iv();
            else if (!strcmp(key, "snap_lines")) e.snap_lines = iv();
            else if (!strcmp(key, "box_col"))    f4(e.box_color);
            else if (!strcmp(key, "skel_col"))   f4(e.skeleton_color);
            else if (!strcmp(key, "text_col"))   f4(e.text_color);
            else if (!strcmp(key, "snap_col"))   f4(e.snap_color);
        } else if (!strcmp(section, "aim")) {
            if      (!strcmp(key, "enabled"))    a.enabled    = iv();
            else if (!strcmp(key, "silent"))     a.silent     = iv();
            else if (!strcmp(key, "rcs"))        a.rcs        = iv();
            else if (!strcmp(key, "always_on"))  a.always_on  = iv();
            else if (!strcmp(key, "fov_circle")) a.fov_circle = iv();
            else if (!strcmp(key, "humanize"))   a.humanize   = iv();
            else if (!strcmp(key, "fov"))        a.fov        = fv();
            else if (!strcmp(key, "smooth"))     a.smooth     = fv();
            else if (!strcmp(key, "prediction")) a.prediction = fv();
            else if (!strcmp(key, "bone"))       a.bone       = iv();
            else if (!strcmp(key, "key"))        a.key        = iv();
        }
    }
    fclose(f);
    printf("  \033[92m[cfg] Loaded -> %s\033[0m\n", kPath);
}

} // namespace cfg_mgr
