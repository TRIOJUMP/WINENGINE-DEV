#include <win/Video/VideoSystem.hpp>
#include <fstream>
#include <iostream>
#include <cmath>
#include <filesystem>
using namespace win::Video;
static int ok=0,bad=0;
static std::string dataPath(const char* name) {
    return (std::filesystem::path(__FILE__).parent_path() / "data" / "video" / name).string();
}
#define CHECK(c) do{ if(c) ok++; else { bad++; std::cout<<"FAIL l."<<__LINE__<<": "<<#c<<"\n"; } }while(0)

struct NullSink : IAudioSink {
  static inline size_t pushed=0; static inline int plays=0, stops=0, clears=0; static inline float vol=-1; static inline unsigned rate=0,ch=0; static inline long long energy=0;
  void start(unsigned r,unsigned c) override {rate=r;ch=c;}
  void push(const int16_t* s,size_t n) override {pushed+=n; for(size_t i=0;i<n;i++) energy+=std::abs((int)s[i]);}
  void play() override {plays++;} void pause() override {} void stop() override {stops++;} void clear() override {clears++;} void setVolume(float v) override {vol=v;}
};

static void run(VideoPlayer& p,double secs,float dt=1.f/60.f){ for(double t=0;t<secs;t+=dt) p.update(dt); }
static unsigned long long texSum(const sf::Texture& t){ auto img=t.copyToImage(); unsigned long long s=0; auto sz=img.getSize(); for(unsigned y=0;y<sz.y;y+=7)for(unsigned x=0;x<sz.x;x+=7){auto c=img.getPixel({x,y}); s+=c.r+c.g+c.b;} return s; }

int main(){
  if (!std::filesystem::exists(dataPath("a.mpg"))) {
    std::cout << "Missing test data: " << dataPath("a.mpg") << "\n";
    return 2;
  }
  sf::Window win(sf::VideoMode({64u,64u}),"t");
  // --- layout pure
  { auto l=computeVideoLayout({320,240},sf::FloatRect({0,0},{640,240}),VideoFit::Contain); CHECK(std::fabs(l.dest.size.x-320)<1e-3 && std::fabs(l.dest.position.x-160)<1e-3);
    l=computeVideoLayout({320,240},sf::FloatRect({0,0},{640,240}),VideoFit::Cover); CHECK(l.dest.size.x==640 && l.source.size.x==320 && l.source.size.y==120 && l.source.position.y==60);
    l=computeVideoLayout({320,240},sf::FloatRect({0,0},{100,100}),VideoFit::Original); CHECK(l.dest.size.x==100 && l.source.size.x==100 && l.source.position.x==110);
    l=computeVideoLayout({320,240},sf::FloatRect({10,20},{200,100}),VideoFit::Stretch); CHECK(l.dest.size.x==200 && l.source.size.x==320);
    l=computeVideoLayout({0,0},sf::FloatRect({0,0},{10,10}),VideoFit::Contain); CHECK(l.dest.size.x==10); }
  // --- sous-titres
  { SubtitleTrack t; std::string err; std::ifstream f(dataPath("s.srt").c_str()); std::string c((std::istreambuf_iterator<char>(f)),{}); CHECK(t.parseSrt(c,&err)); CHECK(t.cues().size()==2);
    CHECK(t.cueAt(0.7) && t.cueAt(0.7)->text=="Bonjour\nmonde"); CHECK(!t.cueAt(1.0)); CHECK(!t.cueAt(0.1)); CHECK(t.cueAt(1.5)&&t.cueAt(1.5)->text=="Salut");
    CHECK(std::fabs(t.cues()[1].start-1.2)<1e-9);
    SubtitleTrack u; CHECK(u.parseSrt("\xEF\xBB\xBF" "1\r\n00:01:02.5 --> 00:01:03.000 X1:0\r\nhi\r\n\r\n",&err)&&std::fabs(u.cues()[0].start-62.5)<1e-9);
    SubtitleTrack v; CHECK(!v.parseSrt("rien du tout",&err)); CHECK(!v.parseSrt("1\n00:00:05,000 --> 00:00:01,000\nx\n",&err)); u.add({0.1,0.2,"early"}); CHECK(u.cues().front().text=="early"); }
  // --- lecture
  { VideoPlayer p(AudioSinkFactory([]{return std::make_unique<NullSink>();}));
    CHECK(p.open(dataPath("a.mpg").c_str())); CHECK(p.info().width==320&&p.info().height==240&&p.info().hasAudio); CHECK(std::fabs(p.info().fps-25)<0.1); CHECK(std::fabs(p.duration()-2.0)<0.3);
    CHECK(NullSink::rate==44100 && NullSink::ch==2);
    CHECK(p.state()==VideoState::Idle); CHECK(p.frameCount()==1); CHECK(p.texture().getSize().x==320);
    auto poster=texSum(p.texture()); CHECK(poster>0); CHECK(p.texture().copyToImage().getPixel({10,10}).a==255);
    p.play(); CHECK(p.isPlaying()); run(p,0.5); CHECK(p.frameCount()>8); CHECK(p.time()>0.3&&p.time()<0.8); CHECK(p.consumeNewFrame()); CHECK(!p.consumeNewFrame());
    CHECK(NullSink::pushed>0); auto mid=texSum(p.texture()); CHECK(mid!=poster);
    p.pause(); auto tp=p.time(); auto fc=p.frameCount(); run(p,0.5); CHECK(p.time()==tp && p.frameCount()==fc);
    p.resume(); run(p,5.0); CHECK(p.isFinished()); double expectedSamples=2.0*44100*2; CHECK(NullSink::pushed>expectedSamples*0.9 && NullSink::pushed<expectedSamples*1.5); CHECK(NullSink::energy>1000000);
    // play() apres fin repart du debut
    p.play(); CHECK(p.isPlaying()&&p.time()<0.1); 
    // seek
    p.seek(1.0); CHECK(std::fabs(p.time()-1.0)<0.1); run(p,0.2); CHECK(p.time()>1.0);
    p.seek(999); CHECK(p.time()<=2.1);
    p.stop(); CHECK(p.state()==VideoState::Idle && p.time()<0.05);
    // callback fin + loop
    int fin=0; p.setOnFinished([&]{fin++;}); p.play(); run(p,3.0); CHECK(fin==1);
    p.setLoop(true); p.play(); run(p,5.0); CHECK(p.isPlaying()&&fin==1);
    // volume / mute
    p.setVolume(0.5f); CHECK(NullSink::vol==0.5f); p.setMuted(true); CHECK(NullSink::vol==0.f); p.setMuted(false); CHECK(NullSink::vol==0.5f);
    // gros dt (blocage) ne casse rien
    p.setLoop(false); p.stop(); p.play(); p.update(30.f); CHECK(p.time()<0.6);
    // draw
    sf::RenderTexture rt({400u,400u}); rt.clear(); p.draw(rt,sf::FloatRect({0,0},{400,400}),VideoFit::Contain); rt.display(); auto img=rt.getTexture().copyToImage(); auto c=img.getPixel({200,200}); CHECK(c.r+c.g+c.b>0); CHECK(img.getPixel({200,5})==sf::Color::Black);
  }
  // --- sans audio, memoire, erreurs
  { VideoPlayer p(AudioSinkFactory([]{return std::make_unique<NullSink>();})); CHECK(p.open(dataPath("silent.mpg").c_str())); CHECK(!p.info().hasAudio); p.play(); run(p,2.0); CHECK(p.isFinished());
    std::ifstream f(dataPath("a.mpg").c_str(),std::ios::binary); std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)),{}); VideoPlayer m(AudioSinkFactory([]{return std::make_unique<NullSink>();})); CHECK(m.openMemory(d)); m.play(); run(m,0.5); CHECK(m.frameCount()>5);
    VideoPlayer e(AudioSinkFactory([]{return std::make_unique<NullSink>();})); CHECK(!e.open("nexiste.mpg")); CHECK(e.state()==VideoState::Error && !e.lastError().empty()); e.play(); e.update(1); e.seek(1); e.stop();
    const auto junk=(std::filesystem::temp_directory_path()/"wintools-junk.mpg").string(); std::ofstream(junk)<<"ceci n'est pas une video"; CHECK(!e.open(junk)); std::filesystem::remove(junk); CHECK(!e.openMemory({})); 
    VideoPlayer n(AudioSinkFactory([]{return std::make_unique<NullSink>();})); n.play(); n.update(1); CHECK(!n.isOpen()); 
    p.open(dataPath("a.mpg").c_str()); CHECK(p.isOpen()); VideoPlayer mv(std::move(p)); CHECK(mv.isOpen()); mv.play(); run(mv,0.2); }
  // --- manager
  { VideoManager vm(AudioSinkFactory([]{return std::make_unique<NullSink>();}));
    CHECK(vm.load("a",dataPath("a.mpg").c_str())); CHECK(vm.load("s",dataPath("silent.mpg").c_str())); CHECK(!vm.load("x","nope.mpg")); CHECK(vm.has("a")&&!vm.has("x")&&vm.ids().size()==2);
    CHECK(vm.loadSubtitles("a",dataPath("s.srt").c_str())); CHECK(!vm.loadSubtitles("zz",dataPath("s.srt").c_str())); 
    std::vector<std::string> log; 
    CutsceneOptions o1; o1.skipDelay=0.2f; o1.onStarted=[&]{log.push_back("a:start");}; o1.onFinished=[&]{log.push_back("a:end");}; o1.onSkipped=[&]{log.push_back("a:skip");};
    CutsceneOptions o2; o2.onStarted=[&]{log.push_back("s:start");}; o2.onFinished=[&]{log.push_back("s:end");};
    vm.setOnCutsceneEnded([&](const std::string& id,bool sk){log.push_back("G:"+id+(sk?":sk":":ok"));});
    CHECK(vm.playCutscene("a",o1)); CHECK(vm.isCutsceneActive()&&vm.currentCutscene()=="a"); CHECK(vm.enqueueCutscene("s",o2)&&vm.queuedCutscenes()==1); CHECK(!vm.enqueueCutscene("nope"));
    // skip trop tot : ignore mais consomme
    sf::Event ev=sf::Event::KeyPressed{sf::Keyboard::Key::Space,sf::Keyboard::Scan::Space,false,false,false,false};
    CHECK(vm.handleEvent(ev)); CHECK(vm.currentCutscene()=="a");
    CHECK(!vm.handleEvent(sf::Event::Closed{}));
    for(int i=0;i<30;i++) vm.update(1.f/60); // 0.5 s
    CHECK(vm.currentSubtitle("a")=="Bonjour\nmonde" || vm.currentSubtitle("a").empty()==false);
    CHECK(vm.handleEvent(ev)); CHECK(vm.currentCutscene()=="s"&&vm.queuedCutscenes()==0);
    for(int i=0;i<120;i++) vm.update(1.f/60);
    CHECK(!vm.isCutsceneActive());
    std::vector<std::string> want={"a:start","s:start"}; 
    // ordre : a:start, [a skipped: a:skip, G:a:sk], s:start, s:end, G:s:ok
    CHECK(log.size()==6); if(log.size()==6){ CHECK(log[0]=="a:start"&&log[1]=="a:skip"&&log[2]=="G:a:sk"&&log[3]=="s:start"&&log[4]=="s:end"&&log[5]=="G:s:ok"); }
    // callback qui re-enfile depuis onFinished
    log.clear(); CutsceneOptions o3; o3.onFinished=[&]{ log.push_back("chain"); vm.playCutscene("s"); };
    vm.playCutscene("s",o3); for(int i=0;i<90;i++) vm.update(1.f/60);  CHECK(log.size()==2&&log[0]=="chain"&&log[1]=="G:s:ok"&&vm.isCutsceneActive()); vm.stopCutscenes(); CHECK(!vm.isCutsceneActive());
    // callback qui decharge la video courante
    CutsceneOptions o4; o4.onFinished=[&]{ vm.unload("s"); }; vm.playCutscene("s",o4); for(int i=0;i<120;i++) vm.update(1.f/60); CHECK(!vm.has("s")&&!vm.isCutsceneActive());
    // unload pendant lecture
    CHECK(vm.playCutscene("a")); vm.unload("a"); CHECK(!vm.isCutsceneActive());
    // volume
    vm.load("a",dataPath("a.mpg").c_str()); vm.setMasterVolume(0.25f); CHECK(std::fabs(vm.get("a")->volume()-0.25f)<1e-6); vm.setVideoVolume("a",0.5f); CHECK(std::fabs(vm.get("a")->volume()-0.125f)<1e-6);
    // video "tele" non cinematique mise a jour par update()
    vm.get("a")->play(); for(int i=0;i<30;i++) vm.update(1.f/60); CHECK(vm.get("a")->time()>0.3);
    // dessin cinematique
    CutsceneOptions o5; o5.fadeIn=0.f; vm.playCutscene("a",o5); for(int i=0;i<30;i++) vm.update(1.f/60);
    sf::RenderTexture rt({320u,200u}); rt.clear(sf::Color::Red); vm.drawCutscene(rt); rt.display(); auto img=rt.getTexture().copyToImage(); CHECK(img.getPixel({1,1})==sf::Color::Black); auto c=img.getPixel({160,100}); CHECK(c.r+c.g+c.b>0);
    vm.unloadAll(); CHECK(vm.ids().empty()&&!vm.isCutsceneActive()); }
  std::cout<<ok<<" ok "<<bad<<" bad\n"; return bad==0?0:1;
}
