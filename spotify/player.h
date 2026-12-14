#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    bool logged, active, playing, can_play, can_pause, next, prev, seek;
    char uri[256], title[512], artist[512], album[512], cover[512], status[32];
    int64_t position, duration, sampled;
    double speed;
    unsigned queue_revision;
} Player;
bool allowed(const Player *,const char *,const char *);
bool player_event(Player *, const char *, int64_t wall_ms, int64_t mono_ms);
int64_t player_position(const Player *, int64_t mono_ms);
