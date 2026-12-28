// Generated from plant_defs.py
constexpr SeedRow seedlings[]={
 {oakId,oakName,oakSearch},
 {"gk_birch","GREENKEEPER BIRKE - SETZLING","greenkeeper birke - setzling"},
 {"gk_pine","GREENKEEPER KIEFER - SETZLING","greenkeeper kiefer - setzling"},
 {"gk_maple","GREENKEEPER AHORN - SETZLING","greenkeeper ahorn - setzling"},
 {"gk_beech","GREENKEEPER BUCHE - SETZLING","greenkeeper buche - setzling"},
 {"gk_linden","GREENKEEPER LINDE - SETZLING","greenkeeper linde - setzling"},
 {"gk_fir","GREENKEEPER TANNE - SETZLING","greenkeeper tanne - setzling"},
 {"gk_shrub_s","GREENKEEPER STRAUCH KLEIN","greenkeeper strauch klein"},
 {"gk_shrub_l","GREENKEEPER STRAUCH GROSS","greenkeeper strauch gross"},
 {"gk_hedge2","GREENKEEPER HECKE 2 M","greenkeeper hecke 2 m"},
 {"gk_hedge4","GREENKEEPER HECKE 4 M","greenkeeper hecke 4 m"},
 {"gk_flower_r","GREENKEEPER BLUME ROT","greenkeeper blume rot"},
 {"gk_flower_y","GREENKEEPER BLUME GELB","greenkeeper blume gelb"},
 {"gk_flower_w","GREENKEEPER BLUME WEISS","greenkeeper blume weiss"},
 {"gk_flower_p","GREENKEEPER BLUME VIOLETT","greenkeeper blume violett"},
 {"gk_cover","GREENKEEPER BODENDECKER","greenkeeper bodendecker"},
 {"gk_pallet_fl","GREENKEEPER BLUMENPALETTE","greenkeeper blumenpalette"},
 {"gk_pallet_gc","GREENKEEPER BODENDECKERPALETTE","greenkeeper bodendeckerpalette"},
 {"gk_saw","GREENKEEPER KETTENSAEGE","greenkeeper kettensaege motorsaege saege chainsaw"},
};
constexpr int ITEM_COUNT=sizeof(seedlings)/sizeof(seedlings[0]);
constexpr int SAW=ITEM_COUNT-1,PLANT_COUNT=SAW;
enum PlantCategory {NATIVE,TREE,SHRUB,HEDGE,POT,PALLET};
struct PlantRule{PlantCategory category;float depth,scale,spacing;};
constexpr PlantRule rules[]={
 {NATIVE,0.340f,1.000f,2.500f},
 {NATIVE,0.340f,1.000f,2.500f},
 {NATIVE,0.340f,1.000f,2.500f},
 {TREE,0.280f,3.000f,2.200f},
 {TREE,0.280f,3.200f,2.200f},
 {TREE,0.280f,3.000f,2.200f},
 {TREE,0.280f,3.500f,2.200f},
 {SHRUB,0.220f,2.000f,0.650f},
 {SHRUB,0.220f,2.200f,0.900f},
 {HEDGE,0.190f,1.700f,0.760f},
 {HEDGE,0.190f,1.700f,1.000f},
 {POT,0.190f,1.750f,0.450f},
 {POT,0.190f,1.750f,0.450f},
 {POT,0.190f,1.750f,0.450f},
 {POT,0.190f,1.750f,0.450f},
 {POT,0.190f,1.850f,0.450f},
 {PALLET,0.000f,1.000f,0.000f},
 {PALLET,0.000f,1.000f,0.000f},
};
constexpr bool valid_kind(int k){return k>=0&&k<PLANT_COUNT;}
constexpr bool custom_plant(int k){return valid_kind(k)&&rules[k].category!=NATIVE&&rules[k].category!=PALLET;}
constexpr bool is_pot(int k){return valid_kind(k)&&rules[k].category==POT;}
constexpr bool is_pallet(int k){return valid_kind(k)&&rules[k].category==PALLET;}
constexpr bool depot_item(int k){return valid_kind(k);}
constexpr int POT_FIRST=11,PALLET_FIRST=16,PALLET_CAPACITY=6;
