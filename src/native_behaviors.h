#ifndef OUTDOOR_NATIVE_BEHAVIORS_H
#define OUTDOOR_NATIVE_BEHAVIORS_H
/* Native profiles admitted by the outdoor bridge. */
/* dItem::Kind from the pinned d_item.hpp. These display objects have native
 * item resources; ordinary dropped/buried variants remain vanilla. */
static int outdoor_display_kind(unsigned kind) {
    /* Kinds with a native floor display actor in the original BITM table:
     * furniture, wearables, catches, fossils/gyroids/art, design objects,
     * shells, umbrellas, flowers, balloons and pinwheels. */
    return (kind>=3&&kind<=8) || (kind>=11&&kind<=13) ||
           (kind>=17&&kind<=21) || kind==23 || kind==24 || kind==31 ||
           kind==52 || kind==56 || kind==57 || kind==76 || kind==78;
}
static int native_behavior_admitted(unsigned function) {
    switch(function) {
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
    case 0x05:
    case 0x06:
    case 0x07:
    case 0x08:
    case 0x09:
    case 0x0a:
    case 0x0b:
    case 0x0c:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1a:
    case 0x1b:
    case 0x1c:
    case 0x1d:
    case 0x23:
    case 0x24:
    case 0x25:
    case 0x27:
    case 0x28:
    case 0x29:
    case 0x2a:
    case 0x2b:
    case 0x2c:
    case 0x2d:
    case 0x2e:
    case 0x2f:
    case 0x30:
    case 0x32:
    case 0x33:
    case 0x34:
    case 0x35:
    case 0x3c:
    case 0x3d:
    case 0x3f:
    case 0x40:
        return 1;
    default: return 0;
    }
}
static int native_render_admitted(unsigned function,unsigned kind) {
    return kind==12 || native_behavior_admitted(function);
}
#endif
