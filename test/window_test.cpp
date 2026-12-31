// Window check (Linux, needs a display such as Xvfb): opens the real window, uses the preset menu several times in a row,
// then picks every factory preset and compares every fader and knob with the plugin's settings. Exit code 0 = pass.
// The 2.0.0 menu opened once and never again, because its list never told the ComboBox it had closed.
#include <map>
#include <sstream>
#include <juce_audio_utils/juce_audio_utils.h>
#define private public
#define protected public
#include "../Source/PluginEditor.h"
#undef private
#undef protected
#include <dlfcn.h>
static int fails=0; static int xerr(void*,void*){return 0;}
static void run(int ms){ juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }
static bool menuOpen(){ for(int i=0;i<juce::Desktop::getInstance().getNumComponents();++i){auto*c=juce::Desktop::getInstance().getComponent(i); if(c->isVisible()&&c->getName()=="menu") return true;} return false; }
static void click(juce::Component&c){ auto now=juce::Time::getCurrentTime(); auto src=juce::Desktop::getInstance().getMainMouseSource(); juce::MouseEvent e(src,{10.f,10.f},juce::ModifierKeys::leftButtonModifier,1.f,0,0,0,0,&c,&c,now,{10.f,10.f},now,1,false); c.mouseDown(e); c.mouseUp(e); }
int main(){ juce::ScopedJuceInitialiser_GUI gui; if(auto*h=dlopen("libX11.so.6",RTLD_NOW)) ((void*(*)(int(*)(void*,void*)))dlsym(h,"XSetErrorHandler"))(xerr); setvbuf(stdout,nullptr,_IOLBF,0); PossessedProcessor p; p.prepareToPlay(48000,256);
 PossessedEditor e(p); e.setVisible(true); e.addToDesktop(0); run(200); auto&P=e.panel;
 for(int k=0;k<4;++k){ juce::Desktop::setMousePosition({820,300}); run(50); click(P.presetBox); run(250); bool o=menuOpen(); printf("%s open menu, try %d\n",o?"ok  ":"FAIL",k+1); if(!o)++fails; 
   if(k==2) juce::PopupMenu::dismissAllActiveMenus(); else for(int i=0;i<juce::Desktop::getInstance().getNumComponents();++i){auto*c=juce::Desktop::getInstance().getComponent(i); if(c->getName()=="menu"){ c->exitModalState(k+3); } } run(250); printf("   now on %s\n",P.presetBox.getText().toRawUTF8()); }
 int bad=0; for(int i=0;i<p.getNumPrograms();++i){ P.presetBox.setSelectedId(i+1,juce::sendNotificationSync); run(120);
   auto vals=poss::factoryPresets()[(size_t)i]; std::map<juce::String,float> want; for(auto&[a,b]:vals.values) want[a]=b; poss::addBlendToOldSettings(want);
   for(auto&[id,v]:want){ float got=p.apvts.getRawParameterValue(id)->load(); if(std::abs(got-v)>std::max(.02f,std::abs(v)*.01f)){printf("FAIL %s %s want %g got %g\n",vals.name,id.toRawUTF8(),v,got);++bad;} }
   const char* mix[]={"demonMix","legionMix","castratoMix","hellSpawnMix","warZoneMix","tonguesMix","bansheeMix","swarmMix"};
   juce::String s; for(size_t k=0;k<P.sounds.size();++k){ float v=(float)P.sounds[k].strip->fader.getValue(); float w=p.apvts.getRawParameterValue(mix[k])->load(); if(std::abs(v-w)>.01){printf("FAIL fader %s %g vs %g\n",mix[k],v,w);++bad;} if(v>0) s<<P.sounds[k].title<<" "<<int(v*100)<<"  "; }
   for(auto&k:P.knobs){ auto*pr=p.apvts.getParameter(k->slider.getComponentID()); float w=pr->convertFrom0to1(pr->getValue()); if(std::abs(k->slider.getValue()-w)>std::max(.02f,std::abs(w)*.01f)){printf("FAIL knob %s shows %g is %g\n",k->label.getText().toRawUTF8(),k->slider.getValue(),w);++bad;} }
   printf("%-20s card: %-11s faders: %s\n",vals.name,P.sounds[(size_t)P.selected].title.toRawUTF8(),s.toRawUTF8()); }
 printf("%d wrong values, %d menu failures\n",bad,fails); fflush(stdout); _Exit(bad+fails); }
