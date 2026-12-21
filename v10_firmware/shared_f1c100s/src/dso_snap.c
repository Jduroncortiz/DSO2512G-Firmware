#include "dso_snap.h"
void dso_snap_init(struct dso_snapctl *c)
{
    uint8_t *p = (uint8_t *)c; for (uint32_t i = 0; i < sizeof *c; i++) p[i] = 0;
    c->latest = c->writing = c->streaming = c->pinned = -1; c->next_id = 1;
}
struct dso_snap *dso_snap_begin(struct dso_snapctl *c)
{
    int s = -1, k;
    if (c->writing >= 0) { c->skipped++; return 0; }
    for (k = 0; k < 2; k++) if (k != c->streaming && k != c->pinned && k != c->latest) { s = k; break; }      /* prefer a slot that is not published */
    if (s < 0) for (k = 0; k < 2; k++) if (k != c->streaming && k != c->pinned) { s = k; break; }                 /* only the published slot is free: it is withdrawn while being rewritten */
    if (s < 0) { c->skipped++; return 0; }
    if (s == c->latest) c->latest = -1;
    c->writing = (int8_t)s; return &c->slot[s];
}
void dso_snap_commit(struct dso_snapctl *c) { if (c->writing < 0) return; c->slot[c->writing].id = c->next_id++; c->latest = c->writing; c->writing = -1; }
void dso_snap_abort(struct dso_snapctl *c) { c->writing = -1; }
const struct dso_snap *dso_snap_acquire(struct dso_snapctl *c)
{
    int s = c->pinned >= 0 ? c->pinned : c->latest;
    if (s < 0) return 0;
    c->streaming = (int8_t)s; return &c->slot[s];
}
void dso_snap_release(struct dso_snapctl *c) { c->streaming = -1; }
int dso_snap_freeze(struct dso_snapctl *c) { if (c->latest < 0) return -1; c->pinned = c->latest; return 0; }
void dso_snap_unfreeze(struct dso_snapctl *c) { c->pinned = -1; }
