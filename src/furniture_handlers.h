/* Source-level behavior dispatch. New native-backed adapters may be registered
 * here by BITM category and sound profile, rather than localized item names.
 * Handlers compile into the same position-independent PPC payload. */
enum FurnitureBehavior { FBE_DEFAULT, FBE_INSTRUMENT, FBE_MUSIC_BOX };
static int furniture_behavior(int func,int orgel_profile){
 if(func==0x2d)return FBE_INSTRUMENT;
 if(func==0x09&&orgel_profile)return FBE_MUSIC_BOX;
 return FBE_DEFAULT;
}
