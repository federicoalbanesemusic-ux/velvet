#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <BinaryData.h>
#include "VelvetDSP.h"
#include "PresetBank.h"
#include <atomic>
using namespace juce;
struct Spec {const char* id;const char* name;float lo,hi,def,step;const char* unit;int decimals;};
static constexpr std::array<Spec,4> specs{{
 {"input","Input",-36,36,0,.1f," dB",1},
 {"threshold","Threshold",0,16,4,.1f," dBm",1},
 {"release","Release",.3f,1.3f,.65f,.01f," s",2},
 {"output","Output",-24,24,0,.1f," dB",1}
}};
static constexpr int AW=2172,AH=724,W=1303,H=434;
static constexpr std::array<int,4> knobX{{459,1254,918,1719}};
static const Colour cream(0xffe6d5aa),ink(0xff23251e);
static Rectangle<int> art(int x,int y,int w,int h){
 return Rectangle<int>::leftTopRightBottom(roundToInt(x*float(W)/AW),roundToInt(y*float(H)/AH),roundToInt((x+w)*float(W)/AW),roundToInt((y+h)*float(H)/AH));
}

class Processor final:public AudioProcessor {
public:
 static AudioProcessorValueTreeState::ParameterLayout layout(){
  AudioProcessorValueTreeState::ParameterLayout l;
  for(const auto& s:specs){
   const auto a=AudioParameterFloatAttributes{}.withLabel(s.unit)
     .withStringFromValueFunction([s](float v,int){return String(v,s.decimals)+s.unit;})
     .withValueFromStringFunction([](const String& v){return v.getFloatValue();});
   l.add(std::make_unique<AudioParameterFloat>(ParameterID{s.id,1},s.name,NormalisableRange<float>(s.lo,s.hi,s.step),s.def,a));
  }
  l.add(std::make_unique<AudioParameterBool>(ParameterID{"comp",1},"Compression",true));
  l.add(std::make_unique<AudioParameterBool>(ParameterID{"link",1},"Stereo Link",true));
  l.add(std::make_unique<AudioParameterChoice>(ParameterID{"model",1},"Circuit Profile",StringArray{"436C","124 Studio","124 Cutter"},0));
  return l;
 }
 AudioProcessorValueTreeState state{*this,nullptr,"VELVET_STATE",layout()};
 std::atomic<float> reduction{0};
 std::unique_ptr<dsp::Oversampling<float>> os;
 velvet::Core core;
 std::array<SmoothedValue<double>,6> sm;
 SmoothedValue<double> studioMix,cutterMix;
 int maxBlock=1;
 double sampleRate=48000;
 Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)){}
 const String getName()const override{return "VELVET";}
 bool acceptsMidi()const override{return false;}
 bool producesMidi()const override{return false;}
 bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return .2;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return "Default";}
 void changeProgramName(int,const String&)override{}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{
  auto a=l.getMainInputChannelSet(),b=l.getMainOutputChannelSet();
  return a==b&&(b==AudioChannelSet::mono()||b==AudioChannelSet::stereo());
 }
 double val(const char* id)const{return state.getRawParameterValue(id)->load(std::memory_order_relaxed);}
 void recall(int index){
  if(index<0||index>=int(velvet::presets.size()))return;
  const auto& p=velvet::presets[size_t(index)];
  const auto set=[this](const char* id,float v){
   if(auto* param=state.getParameter(id)){param->beginChangeGesture();param->setValueNotifyingHost(param->convertTo0to1(v));param->endChangeGesture();}
  };
  set("input",p.input);set("threshold",p.threshold);set("release",p.release);set("output",p.output);
  set("comp",p.comp?1.f:0.f);set("link",p.link?1.f:0.f);set("model",float(p.model));
 }
 int matching()const{
  for(size_t i=0;i<velvet::presets.size();i++){
   const auto& p=velvet::presets[i];
   if(std::abs(val("input")-p.input)<.02&&std::abs(val("threshold")-p.threshold)<.02&&std::abs(val("release")-p.release)<.004&&std::abs(val("output")-p.output)<.02&&bool(val("comp"))==p.comp&&bool(val("link"))==p.link&&int(val("model"))==p.model)return int(i)+1;
  }
  return 0;
 }
 void prepareToPlay(double sr,int n)override{
  sampleRate=sr;maxBlock=std::max(1,n);
  os=std::make_unique<dsp::Oversampling<float>>(size_t(getTotalNumOutputChannels()),2,dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,true,true);
  os->initProcessing(size_t(maxBlock));
  setLatencySamples(roundToInt(os->getLatencyInSamples()));
  reset();
 }
 void reset()override{
  if(os)os->reset();
  core.prepare(sampleRate*4.);
  for(size_t i=0;i<sm.size();i++){
   sm[i].reset(sampleRate*4.,i>=4?.04:.025);
   sm[i].setCurrentAndTargetValue(val(i<4?specs[i].id:(i==4?"comp":"link")));
  }
  studioMix.reset(sampleRate*4.,.05);cutterMix.reset(sampleRate*4.,.05);
  studioMix.setCurrentAndTargetValue(int(val("model"))==1?1.:0.);
  cutterMix.setCurrentAndTargetValue(int(val("model"))==2?1.:0.);
  reduction.store(0,std::memory_order_relaxed);
 }
 void releaseResources()override{os.reset();}
 void processBlock(AudioBuffer<float>& b,MidiBuffer& midi)override{
  ScopedNoDenormals noDenormals;midi.clear();
  if(!os||b.getNumChannels()<1)return;
  for(size_t i=0;i<sm.size();i++)sm[i].setTargetValue(val(i<4?specs[i].id:(i==4?"comp":"link")));
  studioMix.setTargetValue(int(val("model"))==1?1.:0.);
  cutterMix.setTargetValue(int(val("model"))==2?1.:0.);
  const int channels=std::min(2,b.getNumChannels());
  // Split unexpectedly oversized host blocks without allocating on the audio thread.
  for(int off=0;off<b.getNumSamples();off+=maxBlock){
   const auto n=std::min(maxBlock,b.getNumSamples()-off);
   dsp::AudioBlock<float> whole(b);
   auto block=whole.getSubBlock(size_t(off),size_t(n));
   auto up=os->processSamplesUp(block);
   float* left=up.getChannelPointer(0);
   float* right=channels==2?up.getChannelPointer(1):nullptr;
   for(size_t i=0;i<up.getNumSamples();i++){
    velvet::Params p{sm[0].getNextValue(),sm[1].getNextValue(),sm[2].getNextValue(),sm[3].getNextValue(),sm[4].getNextValue(),sm[5].getNextValue(),studioMix.getNextValue(),cutterMix.getNextValue()};
    double l=std::isfinite(left[i])?left[i]:0.,r=right&&std::isfinite(right[i])?right[i]:0.;
    core.process(l,r,channels,p);
    left[i]=float(l);if(right)right[i]=float(r);
   }
   os->processSamplesDown(block);
  }
  reduction.store(float(core.meter),std::memory_order_relaxed);
 }
 bool hasEditor()const override{return true;}
 AudioProcessorEditor* createEditor()override;
 void getStateInformation(MemoryBlock& b)override{if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,b);}
 void setStateInformation(const void* data,int bytes)override{
  if(auto xml=getXmlFromBinary(data,bytes))if(xml->hasTagName(state.state.getType())){
   auto saved=ValueTree::fromXml(*xml);
   if(!saved.getChildWithProperty("id","model").isValid()){
    auto model=state.copyState().getChildWithProperty("id","model").createCopy();
    if(model.isValid()){model.setProperty("value",0.0,nullptr);saved.addChild(model,-1,nullptr);}
   }
   state.replaceState(saved);
  }
 }
};

class Look final:public LookAndFeel_V4 {
public:
 Image panel=ImageCache::getFromMemory(BinaryData::Panel_png,BinaryData::Panel_pngSize);
 Image knob=ImageCache::getFromMemory(BinaryData::Knob_png,BinaryData::Knob_pngSize);
 Look(){
  setColour(Label::textColourId,cream);
  setColour(TextEditor::textColourId,cream);setColour(TextEditor::backgroundColourId,ink);
  setColour(TextEditor::outlineColourId,Colours::transparentBlack);setColour(TextEditor::highlightColourId,Colour(0xff8e8058));
  setColour(ComboBox::textColourId,cream);setColour(ComboBox::backgroundColourId,ink);
  setColour(ComboBox::outlineColourId,Colour(0xff77725a));setColour(ComboBox::arrowColourId,cream);
  setColour(PopupMenu::backgroundColourId,ink);setColour(PopupMenu::textColourId,cream);
  setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff817655));
  setColour(PopupMenu::highlightedTextColourId,Colours::white);
  setColour(TextButton::textColourOnId,cream);setColour(TextButton::textColourOffId,cream);
 }
 Slider::SliderLayout getSliderLayout(Slider& s)override{
  const bool small=bool(s.getProperties().getWithDefault("small",false));
  const float sx=s.getWidth()/(small?200.f:280.f),sy=s.getHeight()/(small?214.f:360.f);
  Slider::SliderLayout l;
  l.sliderBounds={0,0,s.getWidth(),roundToInt((small?154.f:274.f)*sy)};
  l.textBoxBounds={roundToInt((small?12.f:40.f)*sx),roundToInt((small?160.f:306.f)*sy),roundToInt((small?176.f:200.f)*sx),roundToInt((small?42.f:47.f)*sy)};
  return l;
 }
 Label* createSliderTextBox(Slider& s)override{
  auto* l=LookAndFeel_V4::createSliderTextBox(s);
  l->setFont(Font(15.f));l->setJustificationType(Justification::centred);
  return l;
 }
 void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float,float,Slider& s)override{
  const bool small=bool(s.getProperties().getWithDefault("small",false));
  const float cx=x+w*.5f,cy=y+h*.5f,diam=w*(small?132.f/200.f:244.f/280.f);
  const float sweep=small?85.f:135.f;
  const float a=(-sweep+2*sweep*pos)*MathConstants<float>::pi/180.f;
  g.setColour(Colours::black.withAlpha(.25f));
  g.fillEllipse(cx-diam*.52f,cy-diam*.45f,diam*1.04f,diam*1.04f);
  if(knob.isValid()){
   const auto tr=AffineTransform::translation(-knob.getWidth()*.5f,-knob.getHeight()*.5f)
     .scaled(diam/knob.getWidth(),diam/knob.getHeight()).rotated(a).translated(cx,cy);
   g.drawImageTransformed(knob,tr);
  }else{
   g.setColour(Colour(0xff37382e));g.fillEllipse(cx-diam*.5f,cy-diam*.5f,diam,diam);
   g.setColour(cream);g.drawLine(cx,cy,cx+std::sin(a)*diam*.39f,cy-std::cos(a)*diam*.39f,2);
  }
 }
 void drawComboBox(Graphics& g,int w,int h,bool down,int,int,int,int,ComboBox&)override{
  // Empty selector and arrow are already photographed on the panel.
  if(down){g.setColour(Colours::white.withAlpha(.08f));g.fillRoundedRectangle(Rectangle<float>(0,0,float(w),float(h)).reduced(.6f),3);}
 }
 Font getComboBoxFont(ComboBox&)override{return Font(12.f);}
 void positionComboBoxText(ComboBox& b,Label& l)override{
  l.setBounds(2,0,jmax(1,b.getWidth()-18),b.getHeight());l.setFont(getComboBoxFont(b));
  l.setJustificationType(Justification::centred);l.setColour(Label::textColourId,cream);
  l.setColour(Label::backgroundColourId,Colours::transparentBlack);
 }
 void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool over,bool down)override{
  // Real circular switch bushings in the artwork; overlay one moving lever
  // with a shaded steel shaft. Up=on, down=off, never two switches.
  const float cx=b.getWidth()*.5f,cy=b.getHeight()*.5f;
  const float scale=b.getWidth()/68.f;
  const float dir=b.getToggleState()?-1.f:1.f;
  const float radius=8.5f*scale, len=23.f*scale;
  const Point<float> base{cx,cy}, tip{cx,cy+dir*len};
  g.setColour(Colours::black.withAlpha(.45f));
  g.drawLine(base.x+1,base.y+1,tip.x+1,tip.y+1,2*radius+2);
  g.setColour(Colour(0xff3d3b31));g.drawLine(base.x,base.y,tip.x,tip.y,2*radius);
  g.setGradientFill(ColourGradient(Colour(0xffbcb9a2),cx-radius,cy,Colour(0xff716d59),cx+radius,cy,false));
  g.drawLine(base.x,base.y,tip.x,tip.y,1.55f*radius);
  g.setGradientFill(ColourGradient(Colour(0xfff0e9ce),tip.x-radius,tip.y-radius,Colour(0xff6d6653),tip.x+radius,tip.y+radius,false));
  g.fillEllipse(tip.x-radius,tip.y-radius,2*radius,2*radius);
  g.setColour(Colour(0xff39382d));g.drawEllipse(tip.x-radius,tip.y-radius,2*radius,2*radius,.65f);
  if(over||down){g.setColour(Colours::white.withAlpha(down?.12f:.06f));g.fillEllipse(tip.x-radius,tip.y-radius,2*radius,2*radius);}
 }
 void drawButtonText(Graphics&,TextButton&,bool,bool)override{}

};

class Editor final:public AudioProcessorEditor,private Timer {
 Processor& p;Look look;
 std::array<Slider,4> sliders;
 std::array<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>,4> att;
 TextButton comp{"COMP"},link{"LINKED"};
 std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> compAtt,linkAtt;
 ComboBox factory;
 float meter=0;
 static Point<float> meterTip(float v){
  constexpr std::array<float,7> xx{{850,918,1004,1085,1165,1251,1319}},yy{{253,223,204,200,206,224,254}};
  v=jlimit(0.f,30.f,v);int i=jmin(5,int(v/5));float f=(v-5*i)/5;
  return {xx[i]+f*(xx[i+1]-xx[i]),yy[i]+f*(yy[i+1]-yy[i])};
 }
 void paintMeter(Graphics& g){
  Graphics::ScopedSaveState save(g);g.addTransform(AffineTransform::scale(float(W)/AW,float(H)/AH));
  g.reduceClipRegion(Rectangle<int>(782,109,607,251));
  const auto tip=meterTip(meter);const Point<float> pivot{1085,354};
  g.setColour(Colour(0xff503e29).withAlpha(.3f));g.drawLine(pivot.x+2,pivot.y+2,tip.x+2,tip.y+2,4.4f);
  g.setColour(Colour(0xff33271c));g.drawLine(pivot.x,pivot.y,tip.x,tip.y,3.8f);
 }
public:
 explicit Editor(Processor& proc):AudioProcessorEditor(proc),p(proc){
  setLookAndFeel(&look);
  for(size_t i=0;i<specs.size();i++){
   auto& s=sliders[i];const auto& v=specs[i];
   s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
   const bool small=i==1||i==2;
   s.getProperties().set("small",small);
   const float sweep=small?85.f:135.f;
   s.setRotaryParameters(MathConstants<float>::pi*(2.f-sweep/180.f),MathConstants<float>::pi*(2.f+sweep/180.f),true);
   s.setTextBoxStyle(Slider::TextBoxBelow,false,95,24);s.setTextValueSuffix(v.unit);
   s.setDoubleClickReturnValue(true,v.def);s.setTitle(v.name);
   s.setColour(Slider::textBoxTextColourId,cream);s.setColour(Slider::textBoxBackgroundColourId,Colours::transparentBlack);
   s.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);s.setColour(Slider::textBoxHighlightColourId,Colour(0xff817657));
   addAndMakeVisible(s);att[i]=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,v.id,s);
   s.setNumDecimalPlacesToDisplay(v.decimals);
  }
  comp.setClickingTogglesState(true);link.setClickingTogglesState(true);
  comp.setTitle("Compression / Tube Line Amp");link.setTitle("Stereo linked / Dual mono");
  comp.setTooltip("Up: compressor. Down: tube line amplifier.");link.setTooltip("Up: stereo linked. Down: dual mono.");
  addAndMakeVisible(comp);addAndMakeVisible(link);
  compAtt=std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"comp",comp);
  linkAtt=std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"link",link);
  for(size_t i=0;i<velvet::presets.size();i++)factory.addItem(velvet::presets[i].name,int(i)+1);
  factory.setTextWhenNothingSelected("Custom");factory.setTitle("Factory presets / Circuit profile");
  factory.onChange=[this]{if(factory.getSelectedId()>0)p.recall(factory.getSelectedId()-1);};
  factory.setSelectedId(p.matching(),dontSendNotification);
  addAndMakeVisible(factory);setSize(W,H);startTimerHz(30);
 }
 ~Editor()override{stopTimer();setLookAndFeel(nullptr);}
 void timerCallback()override{
  const auto target=jlimit(0.f,30.f,p.reduction.load(std::memory_order_relaxed));
  meter+=.35f*(target-meter);if(std::abs(meter-target)<.015f)meter=target;
  const int m=int(p.val("model"));
  factory.setTextWhenNothingSelected(m==1?"Studio / Custom":m==2?"Cutter / Custom":"436C / Custom");
  const auto match=p.matching();if(factory.getSelectedId()!=match)factory.setSelectedId(match,dontSendNotification);
  repaint(art(782,109,607,251));repaint(art(1150,682,208,38));
 }
 void resized()override{
  for(size_t i=0;i<knobX.size();i++){
   const bool small=i==1||i==2;
   sliders[i].setBounds(small?art(knobX[i]-100,480,200,214):art(knobX[i]-140,279,280,360));
  }
  factory.setBounds(art(1584,66,219,43));
  comp.setBounds(art(1903-34,49,68,82));link.setBounds(art(2016-34,49,68,82));
 }
 void paint(Graphics& g)override{
  g.fillAll(Colour(0xff44473a));
  if(look.panel.isValid())g.drawImage(look.panel,Rectangle<float>(0,0,W,H),RectanglePlacement::stretchToFit);
  paintMeter(g);
  g.setColour(cream);g.setFont(Font(11.5f));
  g.drawFittedText(String(velvet::ratio(p.val("threshold")),2)+":1",art(1150,682,208,38),Justification::centred,1);
 }
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
