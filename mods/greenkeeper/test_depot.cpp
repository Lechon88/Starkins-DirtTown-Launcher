#include "depot.cpp"
#include <cassert>
#include <array>
#include <iostream>
int main(){
 std::array<CatalogRow,5> rows{};
 rows[0]={"pipe","Creek pipe","creek pipe",3,1,{}};
 rows[1]={"stock_trailer","Stock trailer","stock trailer",2,1,{}};
 rows[2]={"stock_tool","Stock tool","stock tool",1,1,{}};
 List l{uintptr_t(rows.data()),3,5};
 assert(add_oak_row((uintptr_t)&l,{l.data,l.count})==CatalogResult::Added);
 assert(l.count==4&&rows[3].id==oakId&&rows[3].category==0&&rows[3].spawnable==1);
 assert(add_oak_row((uintptr_t)&l,{l.data,l.count})==CatalogResult::Present&&l.count==4);
 rows[4]={"other","Other","other",1,1,{}};l.count=5;
 remove_own_oak_row((uintptr_t)&l);assert(l.count==4&&strcmp(rows[3].id,"other")==0&&strcmp(rows[0].id,"pipe")==0);
 l.capacity=4;assert(add_oak_row((uintptr_t)&l,{l.data,l.count})==CatalogResult::Full&&l.count==4);
 assert(add_oak_row((uintptr_t)&l,{l.data,1})==CatalogResult::Invalid);
 std::vector<unsigned char> registry(0x60),items(0x70),cfg(0x100);
 auto put=[](auto& v,size_t i,auto a){memcpy(v.data()+i,&a,sizeof a);};
 put(registry,0x30,List{(uintptr_t)items.data(),1,1});put(items,0,(uintptr_t)oakId);put(items,8,uint64_t(strlen(oakId)));put(items,0x60,(uintptr_t)cfg.data());
 put(cfg,0,(uintptr_t)oakName);put(cfg,8,uint64_t(strlen(oakName)));
 assert(oak_loaded((uintptr_t)registry.data()));
 put(cfg,8,uint64_t(2));assert(!oak_loaded((uintptr_t)registry.data()));
 uint8_t item[128]{};float axes[3][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0}};double pos[3]={5,10,7};memcpy(item,axes,sizeof axes);memcpy(item+0x40,pos,sizeof pos);
 OakVisual v{1,tree_scale(1,135),{5,10,7}};
 assert(tree_scale(0,135)==1&&tree_scale(1,45)==2&&tree_scale(1,90)==3&&v.scale==4);
 assert(scale_draw(item,v));memcpy(axes,item,sizeof axes);memcpy(pos,item+0x40,sizeof pos);
 assert(axes[0][0]==4&&axes[1][1]==4&&axes[2][2]==4&&std::abs(pos[1]-8.98)<.00001);
 assert(!scale_draw(item,v)); // already scaled item must not be scaled again
 std::cout<<"PASS depot row: stock entries unchanged, duplicate and full-list guards, exact loaded oak identity\n";
}
