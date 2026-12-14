#include "PluginProcessor.h"
#include "PluginEditor.h"
ReviCompDSAudioProcessor::ReviCompDSAudioProcessor()
 : AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),
   apvts(*this,nullptr,"Parameters",createParameterLayout())
{
 bypassParameter=apvts.getRawParameterValue(bypassParameterID); inputParameter=apvts.getRawParameterValue(inputParameterID);
 attackParameter=apvts.getRawParameterValue(attackParameterID); releaseParameter=apvts.getRawParameterValue(releaseParameterID);
 ratioParameter=apvts.getRawParameterValue(ratioParameterID); aggressiveParameter=apvts.getRawParameterValue(aggressiveParameterID);
 distParameter=apvts.getRawParameterValue(distParameterID); audioHPParameter=apvts.getRawParameterValue(audioHPParameterID);
 bandEmphasisParameter=apvts.getRawParameterValue(bandEmphasisParameterID); mixParameter=apvts.getRawParameterValue(mixParameterID);
 outputParameter=apvts.getRawParameterValue(outputParameterID); presetParameter=apvts.getRawParameterValue(presetParameterID);
}
ReviCompDSAudioProcessor::~ReviCompDSAudioProcessor()=default;
const juce::StringArray& ReviCompDSAudioProcessor::factoryPresetNames()
{
 static const juce::StringArray names{"Init","Gentle Levelling","Vocal Control","Vocal Colour","Bass Punch","Bass Grit","Drum Bus Glue","Drum Crush Parallel","Snare Snap","Opto Vocal","Opto Bass","Sibilance Tamer","Tape Smash","Aggressive 10:1"};
 return names;
}
juce::AudioProcessorValueTreeState::ParameterLayout ReviCompDSAudioProcessor::createParameterLayout()
{
 juce::AudioProcessorValueTreeState::ParameterLayout layout;
 auto pct=juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction([](float v,int){return juce::String((int)std::lround(v))+" %";});
 auto db=juce::AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction([](float v,int){return juce::String(v,1)+" dB";});
 layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{bypassParameterID,1},"Bypass",false));
 layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{inputParameterID,1},"Input",juce::NormalisableRange<float>(-24.0f,24.0f,0.1f),0.0f,db));
 // Attack 0.05..50 ms, Release 50..3500 ms, both log-skewed.
 layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{attackParameterID,1},"Attack",juce::NormalisableRange<float>(0.05f,50.0f,0.001f,0.35f),10.0f,juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction([](float v,int){return juce::String(v, v<1.0f?3:1)+" ms";})));
 layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{releaseParameterID,1},"Release",juce::NormalisableRange<float>(50.0f,3500.0f,0.5f,0.5f),300.0f,juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction([](float v,int){return juce::String((int)std::lround(v))+" ms";})));
 layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ratioParameterID,1},"Ratio",juce::StringArray{"1:1","2:1","3:1","4:1","6:1","10:1 Opto","20:1","Crush"},3));
 layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{aggressiveParameterID,1},"Aggressive Curve",false));
 layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{distParameterID,1},"Dist Mode",juce::StringArray{"Off","Dist 2","Dist 3"},0));
 layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{audioHPParameterID,1},"Audio HP",false));
 layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{bandEmphasisParameterID,1},"Band Emphasis",false));
 layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{mixParameterID,1},"Mix",juce::NormalisableRange<float>(0.0f,100.0f,0.5f),100.0f,pct));
 layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{outputParameterID,1},"Output",juce::NormalisableRange<float>(-24.0f,24.0f,0.1f),0.0f,db));
 layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{presetParameterID,1},"Preset",factoryPresetNames(),0));
 return layout;
}
void ReviCompDSAudioProcessor::setParameterValue(const char* id,float v){ if(auto* p=apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(v)); }
namespace { const char* const snapIDs[]={ReviCompDSAudioProcessor::bypassParameterID,ReviCompDSAudioProcessor::inputParameterID,ReviCompDSAudioProcessor::attackParameterID,ReviCompDSAudioProcessor::releaseParameterID,ReviCompDSAudioProcessor::ratioParameterID,ReviCompDSAudioProcessor::aggressiveParameterID,ReviCompDSAudioProcessor::distParameterID,ReviCompDSAudioProcessor::audioHPParameterID,ReviCompDSAudioProcessor::bandEmphasisParameterID,ReviCompDSAudioProcessor::mixParameterID,ReviCompDSAudioProcessor::outputParameterID}; }
rcds::ParameterSnapshot ReviCompDSAudioProcessor::captureParameterSnapshot(){ rcds::ParameterSnapshot s; s.initialised=true; for(auto* id:snapIDs) if(auto* r=apvts.getRawParameterValue(id)) s.values[id]=r->load(); return s; }
void ReviCompDSAudioProcessor::applyParameterSnapshot(const rcds::ParameterSnapshot& s){ if(!s.initialised) return; for(auto* id:snapIDs){ auto it=s.values.find(id); if(it!=s.values.end()) setParameterValue(id,it->second);} }
void ReviCompDSAudioProcessor::setActiveABSlot(int slot){ slot=juce::jlimit(0,1,slot); if(slot==activeABSlot) return; auto cur=captureParameterSnapshot(); (activeABSlot==0?abSlotA:abSlotB)=cur; activeABSlot=slot; auto& inc=(slot==0?abSlotA:abSlotB); if(!inc.initialised) inc=cur; else applyParameterSnapshot(inc); }
void ReviCompDSAudioProcessor::copyABSlotAToB(){ if(activeABSlot==0||!abSlotA.initialised) abSlotA=captureParameterSnapshot(); abSlotB=abSlotA; }
bool ReviCompDSAudioProcessor::saveUserPreset(const juce::String& n){ return rcds::saveUserPreset(n,captureParameterSnapshot()); }
bool ReviCompDSAudioProcessor::loadUserPreset(const juce::String& n){ rcds::ParameterSnapshot s; if(!rcds::loadUserPreset(n,s)) return false; applyParameterSnapshot(s); return true; }
void ReviCompDSAudioProcessor::applyPresetIfChanged()
{
 const int p=(int)presetParameter->load(); if(lastPreset<0){lastPreset=p;pendingPresetReapply.exchange(-1);return;}
 // An explicit re-apply request for the current preset (editor menu
 // re-selection) applies it even though the preset parameter value
 // did not change. A request for any other index is stale and is
 // dropped; the normal change path handles that case, so a preset
 // is still applied exactly once per change.
 const bool reapply = pendingPresetReapply.exchange(-1)==p;
 if(p==lastPreset && !reapply) return; lastPreset=p;
 // input dB, attack ms, release ms, ratio idx, aggressive, dist idx, audioHP, bandEmph, mix %, output dB
 struct P{float in,atk,rel; int ratio; bool aggr, hp, emph; int dist; float mix,out;};
 static const P presets[14]={
  {0,10,300, 3,false,false,false,0,100,0},   // Init
  {2,20,600, 1,false,false,false,0,100,0},   // Gentle Levelling
  {4,5,250,  3,false,false,true, 0,100,0},   // Vocal Control
  {6,10,300, 2,false,false,false,1,100,0},   // Vocal Colour
  {4,15,200, 4,false,true, false,0,100,0},   // Bass Punch
  {8,8,180,  4,false,false,false,2,100,0},   // Bass Grit
  {3,20,400, 3,false,true, false,0,100,0},   // Drum Bus Glue
  {12,2,150, 7,false,false,false,0,50,0},    // Drum Crush Parallel
  {6,1,80,   6,false,false,false,0,100,0},   // Snare Snap
  {4,10,350, 5,false,false,false,0,100,0},   // Opto Vocal
  {4,15,300, 5,false,true, false,0,100,0},   // Opto Bass
  {5,2,120,  4,false,false,true, 0,100,0},   // Sibilance Tamer
  {10,5,200, 6,false,false,false,2,70,0},    // Tape Smash
  {8,5,250,  5,true, false,false,1,100,0}};  // Aggressive 10:1
 const auto& pr=presets[juce::jlimit(0,13,p)];
 setParameterValue(inputParameterID,pr.in); setParameterValue(attackParameterID,pr.atk); setParameterValue(releaseParameterID,pr.rel);
 setParameterValue(ratioParameterID,(float)pr.ratio); setParameterValue(aggressiveParameterID,pr.aggr?1.0f:0.0f);
 setParameterValue(distParameterID,(float)pr.dist); setParameterValue(audioHPParameterID,pr.hp?1.0f:0.0f);
 setParameterValue(bandEmphasisParameterID,pr.emph?1.0f:0.0f); setParameterValue(mixParameterID,pr.mix); setParameterValue(outputParameterID,pr.out);
}
void ReviCompDSAudioProcessor::prepareToPlay(double sr,int samplesPerBlock)
{
 currentSampleRate=sr; envelope.reset(); detectorShaper.reset(); meterGR=0.0f; currentGRdB.store(0.0f);
 oversampling.initProcessing((juce::uint32)juce::jmax(1,samplesPerBlock));
 wetBuffer.setSize(2, juce::jmax(1,samplesPerBlock));
 smoothedInput.reset(sr,0.005); smoothedOutput.reset(sr,0.005); smoothedMix.reset(sr,0.005); smoothedBypassGain.reset(sr,0.04);
 smoothedInput.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(inputParameter->load()));
 smoothedOutput.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(outputParameter->load()));
 smoothedMix.setCurrentAndTargetValue(mixParameter->load()/100.0f);
 smoothedBypassGain.setCurrentAndTargetValue(bypassParameter->load()>0.5f?0.0f:1.0f);
 lastPreset=-1;
 setLatencySamples((int)std::ceil(oversampling.getLatencyInSamples()));
}
void ReviCompDSAudioProcessor::releaseResources(){}
bool ReviCompDSAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{ const auto& in=layouts.getMainInputChannelSet(); const auto& out=layouts.getMainOutputChannelSet(); return (in==juce::AudioChannelSet::mono()||in==juce::AudioChannelSet::stereo()) && out==juce::AudioChannelSet::stereo(); }
void ReviCompDSAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
 juce::ScopedNoDenormals noDenormals;
 for(auto i=getTotalNumInputChannels(); i<getTotalNumOutputChannels(); ++i) buffer.clear(i,0,buffer.getNumSamples());
 applyPresetIfChanged();
 const int numIn=getTotalNumInputChannels(); const int numSamples=buffer.getNumSamples(); if(numIn<1||getTotalNumOutputChannels()<2) return;
 if(wetBuffer.getNumSamples()<numSamples) wetBuffer.setSize(2,numSamples);
 smoothedInput.setTargetValue(juce::Decibels::decibelsToGain(inputParameter->load()));
 smoothedOutput.setTargetValue(juce::Decibels::decibelsToGain(outputParameter->load()));
 smoothedMix.setTargetValue(mixParameter->load()/100.0f);
 smoothedBypassGain.setTargetValue(bypassParameter->load()>0.5f?0.0f:1.0f);
 const float attackSec=attackParameter->load()/1000.0f;
 const float releaseSec=releaseParameter->load()/1000.0f;
 const int ratioIdx=(int)ratioParameter->load();
 const bool aggressive=aggressiveParameter->load()>0.5f;
 const int distMode=(int)distParameter->load();
 const bool audioHP=audioHPParameter->load()>0.5f;
 const bool bandEmph=bandEmphasisParameter->load()>0.5f;
 const bool opto=rcds::isOptoRatio(ratioIdx);
 const float distAmount=rcds::distDriveForInputDb(inputParameter->load());
 const float* inL=buffer.getReadPointer(0); const float* inR=numIn>1?buffer.getReadPointer(1):inL;
 // Pass 1: detector (linked stereo) + GR at base rate, fill wetBuffer.
 // DSP keeps running even while bypassed; the bypass crossfade is
 // applied at the output mix below.
 for(int n=0;n<numSamples;++n){
   const float inGain=smoothedInput.getNextValue();
   const float dryL=inL[n], dryR=inR[n];
   const float drivenL=dryL*inGain, drivenR=dryR*inGain;
   const float detRaw=std::max(std::abs(drivenL),std::abs(drivenR));
   const float detShaped=detectorShaper.process(detRaw,currentSampleRate,audioHP,bandEmph);
   const float env=envelope.process(std::abs(detShaped),attackSec,releaseSec,opto,currentSampleRate);
   const float detDb=juce::Decibels::gainToDecibels(env,-100.0f);
   const float grDb=rcds::computeGainReductionDb(detDb,ratioIdx,aggressive);
   const float mCoeff = grDb < meterGR ? 0.05f : 0.005f; // VU-like ballistics
   meterGR += mCoeff*(grDb-meterGR); if(n==numSamples-1) currentGRdB.store(meterGR);
   const float grGain=juce::Decibels::decibelsToGain(grDb);
   wetBuffer.setSample(0,n,drivenL*grGain); wetBuffer.setSample(1,n,drivenR*grGain);
 }
 // Pass 2: distortion stage, 2x oversampled ONLY here (identity when
 // Dist is Off, so latency stays constant across mode switches).
 {
   juce::dsp::AudioBlock<float> block(wetBuffer.getArrayOfWritePointers(),2,(size_t)numSamples);
   auto up=oversampling.processSamplesUp(block);
   for(size_t i=0;i<up.getNumSamples();++i) for(int ch=0;ch<2;++ch){ float* d=up.getChannelPointer((size_t)ch); d[i]=rcds::shapeDistortion(d[i],distMode,distAmount); }
   oversampling.processSamplesDown(block);
 }
 float* outL=buffer.getWritePointer(0); float* outR=buffer.getWritePointer(1);
 for(int n=0;n<numSamples;++n){
   const float mix=smoothedMix.getNextValue(); const float outGain=smoothedOutput.getNextValue(); const float wetAmt=smoothedBypassGain.getNextValue();
   const float dryL=inL[n], dryR=inR[n];
   const float procL=(dryL*(1.0f-mix)+wetBuffer.getSample(0,n)*mix)*outGain;
   const float procR=(dryR*(1.0f-mix)+wetBuffer.getSample(1,n)*mix)*outGain;
   outL[n]=dryL*(1.0f-wetAmt)+procL*wetAmt;
   outR[n]=dryR*(1.0f-wetAmt)+procR*wetAmt;
 }
}
juce::AudioProcessorEditor* ReviCompDSAudioProcessor::createEditor(){ return new ReviCompDSAudioProcessorEditor(*this); }
void ReviCompDSAudioProcessor::getStateInformation(juce::MemoryBlock& dest){ if(auto state=apvts.copyState(); state.isValid()){ juce::ValueTree ab("ABState"); ab.setProperty("activeSlot",activeABSlot,nullptr); ab.setProperty("slotA",rcds::snapshotToJSONString(abSlotA),nullptr); ab.setProperty("slotB",rcds::snapshotToJSONString(abSlotB),nullptr); state.addChild(ab,-1,nullptr); std::unique_ptr<juce::XmlElement> xml(state.createXml()); copyXmlToBinary(*xml,dest);} }
void ReviCompDSAudioProcessor::setStateInformation(const void* data,int size){ std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data,size)); if(xml!=nullptr&&xml->hasTagName(apvts.state.getType())){ auto tree=juce::ValueTree::fromXml(*xml); auto ab=tree.getChildWithName("ABState"); abSlotA={}; abSlotB={}; activeABSlot=0; if(ab.isValid()){ abSlotA=rcds::snapshotFromJSONString(ab.getProperty("slotA","").toString()); abSlotB=rcds::snapshotFromJSONString(ab.getProperty("slotB","").toString()); activeABSlot=juce::jlimit(0,1,(int)ab.getProperty("activeSlot",0)); } apvts.replaceState(tree); lastPreset=-1; } }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){ return new ReviCompDSAudioProcessor(); }
