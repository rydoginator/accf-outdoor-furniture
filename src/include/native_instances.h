/* Outdoor actor ownership is independent of the resource cache and item ID.
 * This header has no game calls so the admission invariants can be tested. */
#define NATIVE_ACTOR_CAPACITY 64
enum NativeLifecycle { NATIVE_UNLOADED, NATIVE_PENDING, NATIVE_RESERVED,
    NATIVE_CREATING, NATIVE_ACTIVE, NATIVE_DELETING };
typedef struct NativeInstance {
    /* Logical identity survives unload; generation distinguishes reused slots. */
    struct NativeInstance *next;
    unsigned identity, generation, field, actor_id, actor, last_seen;
    unsigned short item, x, z, layer, rotation, width, depth;
    unsigned lifecycle, pinned, failure, resource_slot, switch_state, wanted, model_ready, requested_until, audio_profile, requested_switch;
    unsigned attempt_tick, state_hint, unwanted_since; /* private, never persisted */
} NativeInstance;
typedef struct {
    NativeInstance *instances;
    unsigned next_identity, next_generation, reserved, peak, pending;
} NativeRegistry;
static NativeInstance *native_find(NativeRegistry *registry, unsigned field,
                                  unsigned x, unsigned z, unsigned layer) {
    for (NativeInstance *p=registry->instances; p; p=p->next)
        if (p->field==field && p->x==x && p->z==z && p->layer==layer) return p;
    return 0;
}
static int native_reserve(NativeRegistry *registry, NativeInstance *instance) {
    /* Creating and deleting actors hold a reservation until teardown completes. */
    if (instance->lifecycle>=NATIVE_RESERVED) return 1;
    if (registry->reserved>=NATIVE_ACTOR_CAPACITY) {
        instance->lifecycle=NATIVE_PENDING;
        return 0;
    }
    instance->generation=++registry->next_generation;
    if (!instance->generation) instance->generation=++registry->next_generation;
    instance->lifecycle=NATIVE_RESERVED;
    ++registry->reserved;
    if (registry->reserved>registry->peak) registry->peak=registry->reserved;
    return 1;
}
static int native_publish(NativeRegistry *registry, NativeInstance *instance, unsigned generation,
                          unsigned actor, unsigned actor_id) {
    /* Reject stale creation results and prevent one actor pointer owning two records. */
    if(instance->lifecycle==NATIVE_ACTIVE && instance->generation==generation && instance->actor==actor && instance->actor_id==actor_id) return 1;
    for(NativeInstance *other=registry->instances;other;other=other->next)
        if(other!=instance && other->actor==actor && actor) return 0;
    if (generation!=instance->generation || !actor || !actor_id ||
        (instance->lifecycle!=NATIVE_RESERVED && instance->lifecycle!=NATIVE_CREATING)) return 0;
    instance->actor=actor;
    instance->actor_id=actor_id;
    instance->lifecycle=NATIVE_ACTIVE;
    return 1;
}
static int native_retired(NativeRegistry *registry, NativeInstance *instance,
                          unsigned generation) {
    /* Called only after native unregister and resource cleanup have finished. */
    if (generation!=instance->generation || instance->lifecycle<NATIVE_RESERVED) return 0;
    instance->actor=instance->actor_id=0;
    instance->lifecycle=NATIVE_UNLOADED;
    --registry->reserved;
    return 1;
}
static NativeInstance *native_at(NativeRegistry *registry, unsigned field,
                                unsigned x, unsigned z, unsigned layer) {
    /* Secondary footprint cells resolve to their anchor instead of duplicating actors. */
    for (NativeInstance *p=registry->instances; p; p=p->next)
        if (p->field==field && p->layer==layer && x>=p->x && z>=p->z &&
            x-p->x<p->width && z-p->z<p->depth) return p;
    return 0;
}

static int native_recently_visible(NativeInstance *p,unsigned ticks) {
    return p->pinned || (p->last_seen && ticks-p->last_seen<=60);
}

static unsigned native_priority(NativeInstance *p,unsigned screen_distance,int contact,unsigned ticks) {
    if(p->pinned || (p->requested_until && (int)(p->requested_until-ticks)>0))return 0;
    unsigned floor=contact?1:0x10000;
    if(screen_distance>0x3fffffff)screen_distance=0x3fffffff;
    if(contact&&screen_distance>0xfffe)screen_distance=0xfffe;
    unsigned score=floor+screen_distance;
    /* Small retention bias within the same priority class, never over contact. */
    if(p->lifecycle>=NATIVE_RESERVED&&p->lifecycle<NATIVE_DELETING)
        score=score-floor>256?score-256:floor;
    return score;
}
