// Headless DSP sanity tests for ReviComp DS.
#include <JuceHeader.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/ParameterSnapshot.h"
#include "../Source/CompDSDSP.h"
#include <cmath>
#include <cstdio>
namespace {
constexpr double SR = 48000.0;
constexpr double PI = 3.141592653589793;
void setParam (ReviCompDSAudioProcessor& p, const char* id, float v) { if (auto* pr = p.getValueTreeState().getParameter (id)) pr->setValueNotifyingHost (pr->convertTo0to1 (v)); }
float getParam (ReviCompDSAudioProcessor& p, const char* id) { return p.getValueTreeState().getRawParameterValue (id)->load(); }
struct Run { double peak=0, rms=0; bool finite=true; float finalGR=0; };
Run render (ReviCompDSAudioProcessor& proc, double seconds, double freq, double amp, long long& sampleIdx)
{
    const int bs=512; int blocks=(int)std::ceil(seconds*SR/bs); juce::AudioBuffer<float> buf(2,bs); juce::MidiBuffer m; Run r; double sum=0; long long tot=0;
    for(int b=0;b<blocks;++b){ buf.clear(); for(int n=0;n<bs;++n){ float s=(float)(amp*std::sin(2*PI*freq*(double)sampleIdx/SR)); buf.setSample(0,n,s); buf.setSample(1,n,s); ++sampleIdx; } proc.processBlock(buf,m); for(int n=0;n<bs;++n){ float l=buf.getSample(0,n); if(!std::isfinite(l)) r.finite=false; r.peak=std::max(r.peak,(double)std::abs(l)); sum+=(double)l*l; ++tot; } }
    r.rms=std::sqrt(sum/(double)std::max<long long>(1,tot)); r.finalGR=proc.getCurrentGRdB(); return r;
}
ReviCompDSAudioProcessor* makeProc (float inputDb, int ratioIdx)
{
    auto* p=new ReviCompDSAudioProcessor(); p->prepareToPlay(SR,512);
    setParam(*p, ReviCompDSAudioProcessor::inputParameterID, inputDb);
    setParam(*p, ReviCompDSAudioProcessor::ratioParameterID, (float)ratioIdx);
    return p;
}
// Magnitude of one harmonic of a static waveshaper fed a sine.
double harmonicMag (int distMode, double harmonic, double freq=1000.0, double amp=0.5)
{
    const int N=48000; double re=0, im=0;
    for(int n=0;n<N;++n){ double ph=2*PI*freq*n/SR; float y=rcds::shapeDistortion((float)(amp*std::sin(ph)),distMode,0.8f); double a=2*PI*harmonic*freq*n/SR; re+=y*std::cos(a); im-=y*std::sin(a); }
    return std::sqrt(re*re+im*im)/(N/2.0);
}
}
int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit; int failures=0; int total=0;
    auto check=[&failures,&total](bool ok,const char* what){ ++total; std::printf("%s: %s\n", ok?"PASS":"FAIL", what); if(!ok) ++failures; };
    // --- Pure GR function: GR grows with detector level at every ratio >= 2:1,
    //     and grows monotonically with ratio at a fixed level.
    {
        bool allGrow=true, allMono=true; float prev=0.0f;
        for(int r=1;r<rcds::numRatios;++r){
            float lo=rcds::computeGainReductionDb(-10.0f,r,false), hi=rcds::computeGainReductionDb(0.0f,r,false);
            std::printf("ratio idx %d: GR(-10 dB)=%.2f GR(0 dB)=%.2f\n", r, lo, hi);
            if(!(hi < lo-0.5f)) allGrow=false;
            if(r>1 && !(hi < prev-0.3f)) allMono=false;
            prev=hi;
        }
        check(allGrow,"pure GR: GR increases with detector/Input level at every ratio >= 2:1");
        check(allMono,"pure GR: GR increases monotonically with ratio at fixed level");
    }
    check(rcds::computeGainReductionDb(10.0f,rcds::ratio1,false)==0.0f,"1:1 gives exactly no GR even for a hot detector");
    check(rcds::kneeDbForRatio(rcds::ratio2,false) > rcds::kneeDbForRatio(rcds::ratio20,false)+4.0f,"knee is softer at low ratios than at 20:1");
    // Crush vs 20:1
    { float g20=rcds::computeGainReductionDb(0.0f,rcds::ratio20,false), gN=rcds::computeGainReductionDb(0.0f,rcds::ratioCrush,false);
      std::printf("GR 20:1=%.2f Crush=%.2f dB\n", g20, gN);
      check(gN < g20-2.0f,"Crush is more aggressive than 20:1 (>2 dB more GR)"); }
    // Aggressive curve changes the curve
    { float gOff=rcds::computeGainReductionDb(-4.0f,rcds::ratio4,false), gOn=rcds::computeGainReductionDb(-4.0f,rcds::ratio4,true);
      std::printf("GR ratio4 Aggressive OFF=%.2f ON=%.2f dB\n", gOff, gOn);
      check(gOn < gOff-0.5f,"Aggressive curve measurably increases GR (curve change)");
      check(rcds::effectiveRatio(rcds::ratio10,true) > rcds::effectiveRatio(rcds::ratio10,false),"Aggressive curve raises the effective ratio at 10:1"); }
    // Opto two-stage / longer tail (pure envelope)
    { auto tailEnv=[](bool opto){ rcds::DetectorEnvelope e; for(int n=0;n<(int)(0.5*SR);++n) e.process(0.9f,0.005f,0.3f,opto,SR); float at=0; for(int n=0;n<(int)(0.5*SR);++n) at=e.process(0.0f,0.005f,0.3f,opto,SR); return at; };
      float tNorm=tailEnv(false), tOpto=tailEnv(true);
      std::printf("envelope 0.5 s after burst: normal=%.3f opto=%.3f\n", tNorm, tOpto);
      check(tOpto > tNorm+0.08f,"10:1 opto release tail is measurably longer than other ratios at same settings");
      check(tOpto < 0.85f,"opto envelope still recovers (not stuck)"); }
    // Distortion harmonics
    { double d2h1=harmonicMag(1,1), d2h2=harmonicMag(1,2), d2h3=harmonicMag(1,3);
      double d3h1=harmonicMag(2,1), d3h2=harmonicMag(2,2), d3h3=harmonicMag(2,3);
      std::printf("Dist2: H1=%.4f H2=%.4f H3=%.4f | Dist3: H1=%.4f H2=%.4f H3=%.4f\n", d2h1,d2h2,d2h3, d3h1,d3h2,d3h3);
      check(d2h2 > 0.02 && d2h2 > d2h3*3.0,"Dist 2 is predominantly even-order (H2 >> H3)");
      check(d3h3 > 0.01 && d3h3 > d3h2*3.0,"Dist 3 is predominantly odd-order (H3 >> H2)");
      check(rcds::shapeDistortion(0.5f,0,0.8f)==0.5f,"Dist Off passes the sample unchanged"); }
    // Detector shaper pure checks
    { rcds::DetectorShaper sh; double sum=0; int cnt=0; for(int n=0;n<(int)(2*SR);++n){ double ph=2*PI*50.0*n/SR; float y=sh.process((float)std::sin(ph),SR,true,false); if(n>(int)(1.5*SR)){ sum+=std::abs(y); ++cnt; } }
      double meanHp=sum/cnt; std::printf("Audio HP detector mean|50 Hz|=%.3f (raw %.3f)\n", meanHp, 2.0/PI);
      check(meanHp < 0.6*(2.0/PI),"Audio HP attenuates a 50 Hz detector signal"); }
    { rcds::DetectorShaper sh; double peak=0; for(int n=0;n<(int)(1*SR);++n){ double ph=2*PI*6000.0*n/SR; float y=sh.process((float)(0.5*std::sin(ph)),SR,false,true); if(n>(int)(0.5*SR)) peak=std::max(peak,(double)std::abs(y)); }
      std::printf("Band Emphasis detector peak (6 kHz, amp 0.5) = %.3f\n", peak);
      check(peak > 0.58,"Band Emphasis boosts a 6 kHz detector signal above its raw peak"); }
    // Processor: GR increases with Input; finite render
    { long long i1=0,i2=0; auto* p1=makeProc(0.0f,rcds::ratio4); auto r1=render(*p1,1.0,440,0.5,i1); delete p1;
      auto* p2=makeProc(12.0f,rcds::ratio4); auto r2=render(*p2,1.0,440,0.5,i2); delete p2;
      std::printf("processor GR Input 0 dB=%.2f +12 dB=%.2f dB\n", r1.finalGR, r2.finalGR);
      check(r1.finite&&r2.finite,"processor renders finite (no NaN/inf)");
      check(r2.finalGR < r1.finalGR-2.0f,"processor GR increases with Input (>2 dB more)"); }
    // Processor: Audio HP reduces GR for a low-frequency signal
    { long long i1=0,i2=0; auto* p1=makeProc(6.0f,rcds::ratio4); auto r1=render(*p1,1.5,50,0.9,i1); delete p1;
      auto* p2=makeProc(6.0f,rcds::ratio4); setParam(*p2,ReviCompDSAudioProcessor::audioHPParameterID,1.0f); auto r2=render(*p2,1.5,50,0.9,i2); delete p2;
      std::printf("50 Hz GR: HP off=%.2f on=%.2f dB\n", r1.finalGR, r2.finalGR);
      check(r2.finalGR > r1.finalGR+1.0f,"Audio HP reduces GR for a low-frequency signal (>1 dB less)"); }
    // Processor: Audio HP does NOT filter the audio path (1:1, no GR)
    { long long idx=0; auto* p=makeProc(0.0f,rcds::ratio1); setParam(*p,ReviCompDSAudioProcessor::audioHPParameterID,1.0f); auto r=render(*p,1.0,50,0.9,idx); delete p;
      std::printf("1:1 + HP on, 50 Hz output RMS=%.4f (dry %.4f)\n", r.rms, 0.9/std::sqrt(2.0));
      check(std::abs(r.rms-0.9/std::sqrt(2.0))<0.05,"Audio HP leaves the audio path unfiltered at 50 Hz"); }
    // Processor: Band Emphasis increases GR for a presence-band signal
    { long long i1=0,i2=0; auto* p1=makeProc(0.0f,rcds::ratio4); auto r1=render(*p1,1.0,6000,0.5,i1); delete p1;
      auto* p2=makeProc(0.0f,rcds::ratio4); setParam(*p2,ReviCompDSAudioProcessor::bandEmphasisParameterID,1.0f); auto r2=render(*p2,1.0,6000,0.5,i2); delete p2;
      std::printf("6 kHz GR: Emphasis off=%.2f on=%.2f dB\n", r1.finalGR, r2.finalGR);
      check(r2.finalGR < r1.finalGR-0.5f,"Band Emphasis increases GR for a presence-band signal"); }
    // Processor: 1:1 passes colour with ~no GR
    { long long idx=0; auto* p=makeProc(6.0f,rcds::ratio1); setParam(*p,ReviCompDSAudioProcessor::distParameterID,2.0f); auto r=render(*p,1.0,440,0.5,idx); delete p;
      std::printf("1:1 + Dist3: GR=%.2f dB, peak=%.3f (dry peak 0.79 incl. input gain)\n", r.finalGR, r.peak);
      check(r.finalGR > -0.5f,"1:1 produces ~no GR while Dist is active");
      check(std::abs(r.peak-0.5*std::pow(10.0,6.0/20.0))>0.02,"1:1 Dist 3 measurably colours the signal (peak differs from clean driven sine)"); }
    // Bypass dry-only
    { long long idx=0; auto* p=makeProc(12.0f,rcds::ratioCrush); setParam(*p,ReviCompDSAudioProcessor::bypassParameterID,1.0f); auto r=render(*p,1.0,440,0.5,idx); std::printf("Bypass rms=%.4f (dry sine rms=%.4f)\n",r.rms,0.5/std::sqrt(2.0)); check(r.finite && std::abs(r.rms-0.5/std::sqrt(2.0))<0.02,"bypass is dry-only (output RMS = dry RMS)"); delete p; }
    // Factory presets
    check(ReviCompDSAudioProcessor::factoryPresetNames().size()==14,"14 factory presets are defined");
    { ReviCompDSAudioProcessor p; p.prepareToPlay(SR,512); juce::AudioBuffer<float> buf(2,512); juce::MidiBuffer mm; buf.clear(); p.processBlock(buf,mm);
      setParam(p,ReviCompDSAudioProcessor::presetParameterID,7.0f); buf.clear(); p.processBlock(buf,mm);
      check(std::abs(getParam(p,ReviCompDSAudioProcessor::ratioParameterID)-7.0f)<0.1f && std::abs(getParam(p,ReviCompDSAudioProcessor::mixParameterID)-50.0f)<0.1f,"Drum Crush Parallel preset applies Crush + Mix 50%");
      setParam(p,ReviCompDSAudioProcessor::presetParameterID,13.0f); buf.clear(); p.processBlock(buf,mm);
      check(getParam(p,ReviCompDSAudioProcessor::aggressiveParameterID)>0.5f && std::abs(getParam(p,ReviCompDSAudioProcessor::ratioParameterID)-5.0f)<0.1f,"Aggressive 10:1 preset applies Aggressive curve + 10:1");
      setParam(p,ReviCompDSAudioProcessor::presetParameterID,11.0f); buf.clear(); p.processBlock(buf,mm);
      check(getParam(p,ReviCompDSAudioProcessor::bandEmphasisParameterID)>0.5f && std::abs(getParam(p,ReviCompDSAudioProcessor::ratioParameterID)-4.0f)<0.1f,"Sibilance Tamer preset applies Band Emphasis + 6:1"); }
    // Snapshot / user preset / A-B
    { rcds::ParameterSnapshot s; s.initialised=true; s.values["input"]=5.0f; s.values["attack"]=2.5f; auto rt=rcds::snapshotFromJSONString(rcds::snapshotToJSONString(s)); check(rt==s,"snapshot JSON round-trip preserves all values"); check(!rcds::snapshotFromJSONString("").initialised,"empty JSON yields uninitialised snapshot"); }
    { const juce::String tn="__TestRoundTrip__"; rcds::ParameterSnapshot s; s.initialised=true; s.values["input"]=3.0f;
      check(rcds::saveUserPreset(tn,s),"user preset file saves"); check(rcds::userPresetExists(tn),"user preset exists after save");
      rcds::ParameterSnapshot ld; bool ok=rcds::loadUserPreset(tn,ld); check(ok&&ld==s,"user preset file round-trip preserves values");
      check(rcds::listUserPresetNames().contains(tn),"user preset appears in name list");
      check(rcds::deleteUserPreset(tn)&&!rcds::userPresetExists(tn),"user preset deletes");
      check(rcds::sanitiseUserPresetName("a/b:c")=="a-b-c","preset name sanitiser strips path characters"); }
    { ReviCompDSAudioProcessor p; setParam(p,ReviCompDSAudioProcessor::inputParameterID,7.0f); p.setActiveABSlot(1);
      check(p.getActiveABSlot()==1,"A/B: active slot switches to B"); check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)-7.0f)<0.1f,"A/B: first switch to B keeps current settings");
      setParam(p,ReviCompDSAudioProcessor::inputParameterID,-3.0f); p.setActiveABSlot(0);
      check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)-7.0f)<0.1f,"A/B: switching back restores A");
      p.setActiveABSlot(1); check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)+3.0f)<0.1f,"A/B: B edits auto-kept");
      juce::MemoryBlock st; p.getStateInformation(st); ReviCompDSAudioProcessor p2; p2.setStateInformation(st.getData(),(int)st.getSize());
      check(p2.getActiveABSlot()==1 && p2.getABSlot(0).initialised && std::abs(p2.getABSlot(0).values.at("input")-7.0f)<0.1f,"A/B: slots survive state save/load"); }
    { ReviCompDSAudioProcessor p; setParam(p,ReviCompDSAudioProcessor::inputParameterID,9.0f); p.copyABSlotAToB();
      check(p.getActiveABSlot()==0 && p.getABSlot(1).initialised && std::abs(p.getABSlot(1).values.at("input")-9.0f)<0.1f,"A->B copy: uninitialised A seeds from live and copies to B");
      setParam(p,ReviCompDSAudioProcessor::inputParameterID,1.0f); check(std::abs(p.getABSlot(1).values.at("input")-9.0f)<0.1f,"A->B copy: later edits do not alter stored B");
      p.setActiveABSlot(1); check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)-9.0f)<0.1f,"A->B copy: switching to B applies copied values"); }

    // --- Editor sequences (preset menu path through the editor) ---
    {
        ReviCompDSAudioProcessor p; p.prepareToPlay(SR,512);
        juce::AudioBuffer<float> buf(2,512); juce::MidiBuffer mm;
        auto pump=[&]{ buf.clear(); p.processBlock(buf,mm); };
        pump(); // initialise the preset-apply poll (lastPreset = Init)
        std::unique_ptr<ReviCompDSAudioProcessorEditor> ed(
            dynamic_cast<ReviCompDSAudioProcessorEditor*>(p.createEditor()));
        check(ed!=nullptr,"editor sequence: editor created");
        std::function<void(int)> menuCallback; int presenterCalls=0;
        ed->setPresetMenuPresenter([&](juce::PopupMenu, std::function<void(int)> cb){
            ++presenterCalls; menuCallback=std::move(cb); });
        auto choose=[&](int id){ ed->openPresetMenu(); auto cb=menuCallback; menuCallback=nullptr; cb(id); pump(); };
        // Select a preset through the menu, edit a value, reselect
        // the SAME preset: the preset value must be restored.
        choose(3); // Vocal Control: Input 4 dB
        check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)-4.0f)<0.1f,
              "editor sequence: menu select applies Vocal Control (Input 4 dB)");
        check(ed->getDisplayedPresetText()=="Vocal Control",
              "editor sequence: preset button shows the selected preset");
        setParam(p,ReviCompDSAudioProcessor::inputParameterID,-10.0f); pump();
        check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)+10.0f)<0.1f,
              "editor sequence: edited Input survives a process block (no spurious re-apply)");
        choose(3); // reselect the same, currently displayed preset
        check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)-4.0f)<0.1f,
              "editor sequence: reselecting the same preset restores its values");
        // Open the menu, select an item, then open it again: the
        // presenter must be reached on every open (no latched state).
        const int opensBefore=ed->getPresetMenuOpenCount();
        choose(2); // Gentle Levelling: Input 2 dB
        check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)-2.0f)<0.1f,
              "editor sequence: second menu open selects Gentle Levelling");
        choose(1); // Init: Input 0 dB
        check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID))<0.1f,
              "editor sequence: third menu open selects Init");
        check(ed->getPresetMenuOpenCount()==opensBefore+2 && presenterCalls>=4,
              "editor sequence: preset menu opens repeatedly (presenter reached every time)");
        // Open the menu and close it without selecting: no change.
        setParam(p,ReviCompDSAudioProcessor::inputParameterID,6.0f); pump();
        choose(0); // dismissed
        check(std::abs(getParam(p,ReviCompDSAudioProcessor::inputParameterID)-6.0f)<0.1f
              && std::abs(getParam(p,ReviCompDSAudioProcessor::presetParameterID))<0.1f,
              "editor sequence: dismissing the menu changes nothing");
        // Ratio stepped knob <-> parameter sync, both ways.
        ed->getRatioSlider().setValue(6.0, juce::sendNotificationSync);
        check(std::abs(getParam(p,ReviCompDSAudioProcessor::ratioParameterID)-6.0f)<0.1f,
              "editor sequence: Ratio knob drives the ratio parameter (20:1)");
        setParam(p,ReviCompDSAudioProcessor::ratioParameterID,1.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(250); // editor timer mirrors it back
        check(std::abs(ed->getRatioSlider().getValue()-1.0)<0.01,
              "editor sequence: external ratio change mirrors onto the Ratio knob (2:1)");
        ed.reset();
    }
    std::printf("%d checks, %d failure(s)\n", total, failures);
    std::printf(failures==0?"ALL TESTS PASSED\n":"%d TEST(S) FAILED\n",failures); return failures==0?0:1;
}
