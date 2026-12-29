#include "../editors/EntityWorkspace.hpp"
#include <iostream>
#include <cmath>
#include <filesystem>
using namespace win::tools;
static int ok=0,bad=0;
#define CHECK(c) do{ if(c) ok++; else { bad++; std::cout<<"FAIL l."<<__LINE__<<": "<<#c<<"\n"; } }while(0)
int main(){
  EntityProfile p; p.name="hero";
  CHECK(!p.toJson().contains("colliders"));          // retro-compat: absent si vide
  for (auto s : {EntityColliderShape::Box,EntityColliderShape::Circle,EntityColliderShape::Capsule,EntityColliderShape::Polygon,EntityColliderShape::Line,EntityColliderShape::Point}) {
    EntityCollider c; c.shape=s; c.name=EntityCollider::shapeName(s); c.semantic="hurtbox"; c.offsetX=3; c.offsetY=-4; c.rotation=30; c.isTrigger=true;
    if(s==EntityColliderShape::Polygon) c.points={{0,0},{10,0},{5,8}};
    if(s==EntityColliderShape::Line) c.points={{0,0},{10,5}};
    if(s==EntityColliderShape::Capsule){c.radius=4;c.height=20;}
    CHECK(c.validate()); CHECK(!c.outline().empty()); p.colliders.push_back(c);
  }
  auto j=p.toJson(); EntityProfile q; std::string err; CHECK(q.fromJson(j,&err)); 
  CHECK(q.colliders.size()==6); CHECK(q.colliders[3].points.size()==3 && q.colliders[2].height==20 && q.colliders[0].isTrigger && q.colliders[0].semantic=="hurtbox" && q.colliders[0].rotation==30);
  CHECK(q.toJson()==j);
  // rotation: box 10x10 offset (0,0) rot 90 -> coin (-5,-5) -> (5,-5)
  EntityCollider b; b.width=10;b.height=10;b.rotation=90; auto o=b.outline(); CHECK(std::fabs(o[0][0]-5)<1e-4 && std::fabs(o[0][1]+5)<1e-4);
  // invalides
  EntityCollider bad1; bad1.shape=EntityColliderShape::Polygon; bad1.points={{0,0},{1,1}}; CHECK(!bad1.validate(&err));
  EntityCollider bad2; bad2.shape=EntityColliderShape::Capsule; bad2.radius=10; bad2.height=5; CHECK(!bad2.validate());
  EntityCollider bad3; bad3.width=NAN; CHECK(!bad3.validate());
  auto jb=j; jb["colliders"][0]["shape"]="hexagon"; EntityProfile r; CHECK(!r.fromJson(jb,&err));
  // ancien format sans colliders
  nlohmann::json old={{"format","wintools.entity"},{"version",1},{"name","x"},{"animation_project","a"},{"default_clip","c"}};
  EntityProfile s; CHECK(s.fromJson(old,&err) && s.colliders.empty());
  // fichier
  const auto tmp = std::filesystem::temp_directory_path() / "wintools-entity-colliders.wtentity.json";
  CHECK(p.save(tmp,&err)); EntityProfile t; CHECK(t.load(tmp,&err) && t.colliders.size()==6);
  std::filesystem::remove(tmp);
  std::cout<<ok<<" ok "<<bad<<" bad\n";
  return bad==0?0:1;
}
