#include "../VirtualKp3.h"
#include <thread>
using namespace kp3;
using M = juce::MidiMessage;

struct LoopbackTests final : juce::UnitTest
{
    LoopbackTests() : UnitTest ("Complete engine with a virtual KP3", "KP3") {}

    void runTest() override
    {
        beginTest ("Finds the KP3, and reports 'receiving' only after real input");
        {
            Rig r;
            expect (r.core->devices->getInputState() == DeviceManager::PortState::open);
            expect (r.core->monitor.getStatus() == ConnectionMonitor::Status::portsOpen);
            r.ports->receive (M::controllerEvent (1, 94, 3));
            r.run (2);
            expect (r.core->monitor.getStatus() == ConnectionMonitor::Status::verified);
        }

        beginTest ("Two KP3-like ports are never guessed");
        {
            Rig r (false);
            r.ports->inputs.push_back ({ "in-3", "KP3 second" });
            r.core->service();
            expect (r.core->devices->getInputState() == DeviceManager::PortState::none);
        }

        beginTest ("Hardware feedback updates the state and is never sent back");
        {
            Rig r;
            r.ports->receive (M::controllerEvent (1, 12, 100));
            r.ports->receive (M::controllerEvent (1, 95, 127));
            r.ports->receive (M::programChange (1, 57));
            r.ports->receive (M::noteOn (1, 38, (juce::uint8) 100));
            r.run (200);
            auto& p = r.core->params;
            expectEquals (toMidi7 (p.get (ControlId::padX)), 100);
            expect (p.isOn (ControlId::hold) && p.isOn (ControlId::sampleC));
            expectEquals (r.core->getProgram(), 57);
            expect (p.originOf (ControlId::padX) == Origin::hardware);
            expectEquals ((int) r.ports->sent.size(), 0);
        }

        beginTest ("MIDI thru cannot create a loop");
        {
            Rig r;
            r.ports->thru = true;
            for (int i = 0; i < 128; ++i) { r.core->params.set (ControlId::fxDepth, fromMidi7 (i), Origin::user); r.run (10); }
            r.run (500);
            expect (r.ports->countCC (94) <= 128);
            expectEquals (r.ports->lastCC (94), 127);
            expect (r.core->params.originOf (ControlId::fxDepth) == Origin::user, "echo is not mistaken for the KP3");
            expect (r.core->feedback.getNumEchoes() > 100);
        }

        beginTest ("Fast movement is limited, final value always arrives");
        {
            Rig r;
            const XYSettings s;
            r.core->pad.touch ({ 0, 0 }, s);
            for (int i = 0; i <= 1000; ++i) { r.core->pad.drag ({ (float) i / 1000.0f, 1.0f - (float) i / 1000.0f }, s); r.run (1); }
            r.core->pad.release (s);
            r.run (100);
            expect (r.ports->countCC (12) <= 103, juce::String (r.ports->countCC (12)));
            expect (r.ports->countCC (12) > 80);
            expectEquals (r.ports->lastCC (12), 127);
            expectEquals (r.ports->lastCC (13), 0);
            expect (r.ports->sent.back().isControllerOfType (92) && r.ports->sent.back().getControllerValue() == 0, "touch-off comes last");
            expect (r.ports->sent[0].isControllerOfType (12) && r.ports->sent[1].isControllerOfType (13) && r.ports->sent[2].isControllerOfType (92),
                    "position precedes touch-on");
        }

        beginTest ("Change threshold still delivers the resting value");
        {
            Rig r;
            r.core->scheduler.settings.threshold = 10;
            r.core->params.set (ControlId::level, fromMidi7 (50), Origin::user); r.run (20);
            r.core->params.set (ControlId::level, fromMidi7 (53), Origin::user); r.run (20);
            expectEquals (r.ports->lastCC (93), 50);
            r.run (100);
            expectEquals (r.ports->lastCC (93), 53);
        }

        beginTest ("A value changed on the KP3 can be set back from the screen");
        {
            Rig r;
            r.core->params.set (ControlId::level, fromMidi7 (40), Origin::user); r.run (20);
            r.ports->receive (M::controllerEvent (1, 93, 90)); r.run (300);
            r.core->params.set (ControlId::level, fromMidi7 (40), Origin::user); r.run (20);
            expectEquals (r.ports->countCC (93), 2);
        }

        beginTest ("Hardware cannot pull a control out of the user's hand");
        {
            Rig r;
            const XYSettings s;
            r.core->pad.touch ({ 0.5f, 0.5f }, s); r.run (5);
            r.ports->receive (M::controllerEvent (1, 12, 3)); r.run (5);
            expectEquals (toMidi7 (r.core->params.get (ControlId::padX)), 64);
        }

        beginTest ("Sample banks: momentary, toggle, one-shot, remap while held");
        {
            Rig r;
            const auto on  = [&] (int n) { return r.ports->count ([n] (auto& m) { return m.isNoteOn() && m.getNoteNumber() == n; }); };
            const auto off = [&] (int n) { return r.ports->count ([n] (auto& m) { return m.isNoteOff() && m.getNoteNumber() == n; }); };
            r.core->samples.press (0); r.core->samples.release (0); r.run (5);
            expect (on (36) == 1 && off (36) == 1, "a press and release within one tick keeps both messages");

            r.core->samples.settings[1].mode = TriggerMode::toggle;
            r.core->samples.press (1); r.core->samples.release (1); r.run (5);
            expect (on (37) == 1 && off (37) == 0);
            r.core->samples.press (1); r.run (5);
            expect (off (37) == 1);

            r.core->samples.settings[2] = { 80, TriggerMode::oneShot, 100 };
            r.core->samples.press (2); r.run (50);
            expect (on (38) == 1 && off (38) == 0);
            r.run (60);
            expectEquals (off (38), 1);

            r.core->samples.press (3); r.run (5);
            auto m = r.core->mapper.get (ControlId::sampleD);
            m.number = 60;
            r.core->setMapping (ControlId::sampleD, m);
            r.core->samples.release (3); r.run (5);
            expect (off (39) == 1 && off (60) == 0, "the note that was started is the one that ends");
        }

        beginTest ("Notes are released on panic, port change and shutdown");
        {
            Rig r;
            const auto offs = [&] { return r.ports->count ([] (auto& m) { return m.isNoteOff(); }); };
            r.core->samples.press (0); r.run (5);
            r.core->panic();
            expectEquals (offs(), 1);
            r.core->samples.press (1); r.run (5);
            r.core->devices->selectOutput ({ "out-2", "Synth" });
            expectEquals (offs(), 2);
            r.core->samples.press (2); r.run (5);
            r.core.reset();
            expect (offs() >= 3);
        }

        beginTest ("Program Change goes first and is followed by a pause");
        {
            Rig r;
            r.core->applyPerformanceState (json::Object().set ("program", 12).set ("fxDepth", 1.0).set ("level", 0.0)
                                               .set ("padX", 0.25).set ("padY", 0.75).set ("hold", true));
            r.run (20);
            expectEquals ((int) r.ports->sent.size(), 1);
            expect (r.ports->sent[0].isProgramChange() && r.ports->sent[0].getProgramChangeNumber() == 12);
            r.run (100);
            expect (r.ports->lastCC (94) == 127 && r.ports->lastCC (93) == 0 && r.ports->lastCC (12) == 32
                    && r.ports->lastCC (13) == 95 && r.ports->lastCC (95) == 127);
            expectEquals (r.ports->countCC (92), 0, "a preset does not press the pad");
            const auto state = r.core->performanceState();
            expectEquals ((int) state["program"], 12);
        }

        beginTest ("Disconnection and automatic reconnection");
        {
            Rig r;
            const auto in = r.ports->inputs, out = r.ports->outputs;
            r.ports->inputs.clear(); r.ports->outputs.clear();
            r.core->service();
            expect (r.core->monitor.getStatus() == ConnectionMonitor::Status::lost);
            r.core->params.set (ControlId::fxDepth, 0.9f, Origin::user);
            r.run (50);
            expectEquals (r.ports->countCC (94), 0);

            r.ports->inputs = in; r.ports->outputs = out;
            r.ports->inputs[0].id = "in-9"; r.ports->outputs[0].id = "out-9";       // other USB socket
            r.core->service();
            r.run (50);
            expect (r.core->monitor.getStatus() == ConnectionMonitor::Status::portsOpen);
            expectEquals (r.ports->lastCC (94), 114, "the change made while offline is delivered");
        }

        beginTest ("A busy port is reported, not ignored");
        {
            Rig r (false);
            r.ports->refuse = true;
            r.core->devices->refresh();
            r.core->devices->selectOutput ({ "out-1", "KP3 MIDI" });
            expect (r.core->devices->getOutputState() == DeviceManager::PortState::failed);
            expect (r.core->monitor.getStatus() == ConnectionMonitor::Status::lost);
        }

        beginTest ("Connection test");
        {
            Rig r;
            r.core->testConnection();
            const auto start = r.core->now();
            r.time = start;
            r.run (100);
            expect (r.core->monitor.getTest() == ConnectionMonitor::Test::waiting);
            r.run (2100);
            expect (r.core->monitor.getTest() == ConnectionMonitor::Test::noReply);
            r.ports->answersIdentity = true;
            r.core->testConnection();
            r.run (5);
            expect (r.core->monitor.getTest() == ConnectionMonitor::Test::passed);
        }

        beginTest ("MIDI Learn picks the control that moved, although the pad sends three CCs");
        {
            Rig r;
            r.core->learn.arm (ControlId::padX);
            r.ports->receive (M::controllerEvent (1, 92, 127));
            for (int i = 0; i < 60; ++i)
            {
                r.ports->receive (M::controllerEvent (1, 30, i * 2));
                r.ports->receive (M::controllerEvent (1, 31, 60 + i / 20));
                r.run (10);
            }
            r.run (1000);
            expect (r.core->learn.getState() == MidiLearnEngine::State::done);
            expectEquals (r.core->mapper.get (ControlId::padX).number, 30);

            r.core->learn.arm (ControlId::padTouch);
            r.ports->receive (M::controllerEvent (1, 30, 44)); r.ports->receive (M::controllerEvent (1, 31, 45));
            r.ports->receive (M::controllerEvent (1, 70, 127)); r.ports->receive (M::controllerEvent (1, 70, 0));
            r.run (1000);
            expectEquals (r.core->mapper.get (ControlId::padTouch).number, 70);

            r.core->learn.arm (ControlId::sampleA);
            r.ports->receive (M::noteOn (5, 60, (juce::uint8) 90)); r.run (1000);
            const auto a = r.core->mapper.get (ControlId::sampleA);
            expect (a.type == MapType::note && a.number == 60 && a.channel == 5);
        }

        beginTest ("MIDI Learn asks before using an occupied assignment");
        {
            Rig r;
            r.core->learn.arm (ControlId::fxDepth);
            for (int i = 0; i < 20; ++i) { r.ports->receive (M::controllerEvent (1, 93, i * 5)); r.run (10); }
            r.run (1000);
            expect (r.core->learn.getState() == MidiLearnEngine::State::confirming);
            expectEquals (r.core->mapper.get (ControlId::fxDepth).number, 94);
            r.core->answerLearnConflict (false);
            expectEquals (r.core->mapper.get (ControlId::fxDepth).number, 94);
        }

        beginTest ("Automation sends touch, positions and release, and yields to the user");
        {
            Rig r;
            AutomationPattern p;
            p.points = { { 0, 0, 0 }, { 1, 1, 1 } };
            p.lengthBeats = 4;
            r.core->automation.add (p);
            r.core->automation.settings.loop = false;
            r.core->clock.setInternalBpm (120);
            r.core->automation.play();
            r.run (1000);
            expectWithinAbsoluteError (r.ports->lastCC (12), 63, 2);
            expectEquals (r.ports->lastCC (92), 127);
            r.core->pad.touch ({ 0.0f, 0.0f }, {}); r.run (50);
            expectEquals (r.ports->lastCC (12), 0);
            r.core->pad.release ({}); r.run (50);
            expect (r.ports->lastCC (12) > 63, "playback continues in time after the user lets go");
            r.run (1200);
            expect (r.core->automation.getState() == XYAutomationEngine::State::stopped);
            expect (r.ports->lastCC (12) == 127 && r.ports->lastCC (13) == 127 && r.ports->lastCC (92) == 0);
        }

        beginTest ("Recording the hardware pad");
        {
            Rig r;
            r.core->recordAutomation();
            r.run (300);
            r.ports->receive (M::controllerEvent (1, 12, 0)); r.ports->receive (M::controllerEvent (1, 13, 0));
            r.ports->receive (M::controllerEvent (1, 92, 127));
            for (int i = 0; i <= 100; ++i) { r.ports->receive (M::controllerEvent (1, 12, i)); r.run (10); }
            r.ports->receive (M::controllerEvent (1, 92, 0)); r.run (400);
            {
                const juce::ScopedLock sl (r.core->lock);
                expect (r.core->automation.finishRecording (r.time, 120));
            }
            const auto* p = r.core->automation.current();
            expect (p != nullptr);
            expectWithinAbsoluteError (p->lengthSeconds, 1.01, 0.05, "waiting time before and after is not included");
            expectWithinAbsoluteError (p->evaluate (0.5, Interpolation::linear)->x, 50.0f / 127.0f, 0.02f);
        }

        beginTest ("Clock output follows the internal tempo; filters block it");
        {
            Rig r;
            r.core->sendClock = true;
            r.run (1000);
            const auto clocks = r.ports->count ([] (auto& m) { return m.isMidiClock(); });
            expectWithinAbsoluteError (clocks, 48, 1);
            r.core->output.filter.clock = false;
            r.run (500);
            expectEquals (r.ports->count ([] (auto& m) { return m.isMidiClock(); }), clocks);
        }

        beginTest ("Message filters");
        {
            Rig r;
            r.core->input.filter.controlChange = false;
            r.ports->receive (M::controllerEvent (1, 94, 99)); r.run (5);
            expect (! r.core->params.isKnown (ControlId::fxDepth));
            r.core->output.filter.programChange = false;
            r.core->selectProgram (4); r.run (100);
            expectEquals ((int) r.ports->sent.size(), 0);
        }

        beginTest ("Settings survive a restart; a damaged file does not stop the start");
        {
            const auto dir = juce::File::createTempFile ("kp3restart");
            {
                Rig r (true, false, dir);
                r.core->setGlobalChannel (7);
                auto m = r.core->mapper.get (ControlId::hold); m.number = 44;
                r.core->setMapping (ControlId::hold, m);
                r.core->programs.toggleFavourite (9);
                r.core->pad.memory[2] = XYPadEngine::Point { 0.25f, 0.75f };
            }
            {
                Rig r (false, false, dir);
                expectEquals (r.core->mapper.getGlobalChannel(), 7);
                expectEquals (r.core->mapper.get (ControlId::hold).number, 44);
                expect (r.core->programs.isFavourite (9));
                expect (r.core->pad.memory[2].has_value() && ! r.core->pad.memory[1].has_value());
                expect (r.core->devices->getOutputState() == DeviceManager::PortState::open, "ports are reopened");
            }
            dir.getChildFile ("settings.json").replaceWithText ("{ \"controller\": [[[");
            { Rig r (false, false, dir); expectEquals (r.core->mapper.getGlobalChannel(), 1); }
            dir.deleteRecursively();
        }

        beginTest ("Controller preset with nonsense values is made harmless");
        {
            Rig r;
            r.core->applyControllerState (juce::JSON::parse (R"({"mapping":{"globalChannel":99,"controls":{"padX":{"number":-4,"channel":"x","min":1e99}}},
                "transmission":{"intervalMs":-5},"clock":{"bpm":0,"source":55},"automation":{"selected":9,"patterns":[{"points":[[5,"a",null],3]}]}})"), true);
            expectEquals (r.core->mapper.getGlobalChannel(), 16);
            expect (r.core->scheduler.settings.intervalMs >= 2);
            r.core->automation.play();
            r.run (50);
            for (const auto& m : r.ports->sent) expect (MidiProtocolParser::isValid (m));
        }

        beginTest ("Plug-in route: exchanges MIDI with the host block, session is restored");
        {
            Rig r (false, true);
            juce::MidiBuffer b;
            b.addEvent (M::controllerEvent (1, 94, 77), 0);
            r.core->hostProcess (b, 133.0, true);
            expect (b.isEmpty(), "input is not passed through");
            r.run (5);
            expectEquals (toMidi7 (r.core->params.get (ControlId::fxDepth)), 77);
            r.core->clock.setSource (ClockSource::host);
            expectEquals (r.core->clock.getBpm(), 133.0);

            r.core->params.set (ControlId::level, 1.0f, Origin::host);
            r.core->samples.press (0);
            r.run (5);
            r.core->hostProcess (b, 133.0, true);
            expectEquals (b.getNumEvents(), 2);

            r.core->setGlobalChannel (4);
            const auto state = juce::JSON::parse (juce::JSON::toString (r.core->sessionState()));
            Rig other (false, true);
            other.core->applySessionState (state);
            expectEquals (other.core->mapper.getGlobalChannel(), 4);
            expectEquals (toMidi7 (other.core->params.get (ControlId::fxDepth)), 77);
        }

        beginTest ("Stress: engine thread, GUI, hardware, audio thread, port switching and presets together");
        {
            Rig r;
            r.core->startEngine();
            std::atomic<bool> stop { false };
            // One hardware callback thread, as in reality; it stops before ports are destroyed.
            std::thread audio ([&] { juce::MidiBuffer b; while (! stop) { r.core->hostProcess (b, 120, true); juce::Thread::sleep (2); } });
            std::thread hardware ([&] { int i = 0; while (! stop) { r.core->input.pushFromDevice (M::controllerEvent (1, 12 + i % 2, i % 128), r.core->now()); ++i; juce::Thread::sleep (1); } });
            const XYSettings s;
            const auto preset = r.core->controllerState();
            for (int i = 0; i < 300; ++i)
            {
                r.core->pad.touch ({ 0.1f, 0.2f }, s);
                r.core->pad.drag ({ (float) (i % 100) / 100.0f, 0.5f }, s);
                r.core->samples.press (i % 4);
                if (i % 10 == 0) r.core->devices->selectOutput (r.ports->outputs[(size_t) (i / 10 % 2)]);
                if (i % 15 == 0) r.core->applyControllerState (preset, false);
                if (i % 7 == 0)  r.core->selectProgram (i % 128);
                r.core->samples.release (i % 4);
                r.core->pad.release (s);
                juce::Thread::sleep (2);
            }
            stop = true;
            audio.join(); hardware.join();
            juce::Thread::sleep (30);
            r.core->panic();
            const juce::ScopedLock sl (r.core->lock);
            int sounding = 0;
            for (const auto& m : r.ports->sent)
            {
                expect (MidiProtocolParser::isValid (m));
                if (m.isNoteOn()) ++sounding;
                if (m.isNoteOff()) --sounding;
            }
            expect (sounding <= 0, "every Note On has its Note Off");
        }
    }
};
static LoopbackTests loopbackTests;
