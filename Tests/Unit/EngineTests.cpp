#include "../VirtualKp3.h"
using namespace kp3;

struct EngineTests final : juce::UnitTest
{
    EngineTests() : UnitTest ("Engines", "KP3") {}

    void runTest() override
    {
        beginTest ("XY conversion and its inverse");
        XYSettings s;
        s.minX = 0.1f; s.maxX = 0.9f; s.sensitivity = 0.5f; s.invertY = true;
        for (float x = 0.15f; x < 0.86f; x += 0.1f)
        {
            const auto back = XYPadEngine::toScreen (XYPadEngine::toValue ({ x, 0.3f }, s), s);
            expectWithinAbsoluteError (back.x, x, 0.001f);
            expectWithinAbsoluteError (back.y, 0.3f, 0.001f);
        }
        const auto corner = XYPadEngine::toValue ({ 1.0f, 0.0f }, XYSettings());
        expect (corner == XYPadEngine::Point (1.0f, 0.0f));

        beginTest ("Smoothing converges and finishes");
        {
            ParameterManager p; XYPadEngine pad (p); XYSettings smooth; smooth.smoothingMs = 50;
            pad.touch ({ 0, 0 }, smooth);
            pad.drag ({ 1, 1 }, smooth);
            pad.advance (50, smooth);
            expectWithinAbsoluteError (p.get (ControlId::padX), 0.632f, 0.01f);
            for (int i = 0; i < 20; ++i) pad.advance (50, smooth);
            expectEquals (p.get (ControlId::padX), 1.0f);
        }

        beginTest ("Interpolation");
        AutomationPattern a;
        a.points = { { 0, 0, 0 }, { 0.5f, 1, 0.5f }, { 1, 0, 1 } };
        for (auto mode : { Interpolation::linear, Interpolation::smooth, Interpolation::cubic })
            for (const auto& p : a.points)
            {
                const auto v = a.evaluate (p.t, mode);
                expect (v.has_value());
                expectWithinAbsoluteError (v->x, p.x, 0.001f);
                expectWithinAbsoluteError (v->y, p.y, 0.001f);
            }
        expectWithinAbsoluteError (a.evaluate (0.25, Interpolation::linear)->x, 0.5f, 0.001f);
        expect (a.evaluate (0.1, Interpolation::smooth)->x < a.evaluate (0.1, Interpolation::linear)->x);
        for (double t = 0; t <= 1; t += 0.01)
        {
            const auto v = *a.evaluate (t, Interpolation::cubic);
            expect (v.x >= 0 && v.x <= 1 && v.y >= 0 && v.y <= 1);
        }
        expect (! AutomationPattern().evaluate (0.5, Interpolation::cubic).has_value());

        beginTest ("Freehand drawing keeps its shape with few points");
        std::vector<juce::Point<float>> circle;
        for (int i = 0; i <= 500; ++i)
            circle.push_back ({ 0.5f + 0.4f * std::cos ((float) i * 0.01256637f), 0.5f + 0.4f * std::sin ((float) i * 0.01256637f) });
        const auto drawn = AutomationPattern::fromDrawing (circle, "Circle");
        expect (drawn.points.size() < 80 && drawn.points.size() > 8, juce::String (drawn.points.size()));
        for (double t = 0; t <= 1; t += 0.01)
        {
            const auto v = *drawn.evaluate (t, Interpolation::linear);
            expectWithinAbsoluteError (juce::Point<float> (v.x, v.y).getDistanceFrom ({ 0.5f, 0.5f }), 0.4f, 0.015f);
        }
        const auto restored = AutomationPattern::fromVar (juce::JSON::parse (juce::JSON::toString (drawn.toVar())));
        expectEquals ((int) restored.points.size(), (int) drawn.points.size());

        beginTest ("Playback length follows beats, seconds and speed");
        XYAutomationEngine e;
        e.add (a);
        e.settings.loop = false;
        e.current()->lengthBeats = 4;
        e.play();
        for (int i = 0; i < 39; ++i) expect (! e.advance (1, 0.1).finished);
        bool finished = e.advance (1, 0.1).finished || e.advance (1, 0.1).finished;
        expect (finished && e.getState() == XYAutomationEngine::State::stopped);
        e.settings.syncToTempo = false; e.settings.speed = 2; e.settings.loop = true;
        e.current()->lengthSeconds = 1;
        e.play();
        e.advance (250, 0);
        expectWithinAbsoluteError (e.getPosition(), 0.5, 1e-9);
        e.pause(); e.advance (250, 0);
        expectWithinAbsoluteError (e.getPosition(), 0.5, 1e-9);
        e.pause(); e.advance (300, 0);
        expectWithinAbsoluteError (e.getPosition(), 0.1, 1e-9, "loops");

        beginTest ("Internal clock: exactly 24 per quarter note");
        for (double bpm : { 60.0, 120.0, 174.5 })
        {
            MidiClockEngine c;
            c.setInternalBpm (bpm);
            int ticks = 0;
            double beats = 0;
            for (int ms = 0; ms <= 60000; ++ms) { const auto t = c.advance (ms); ticks += t.clocksToSend; beats += t.beatDelta; }
            expectWithinAbsoluteError ((double) ticks, bpm * 24.0, 1.0);
            expectWithinAbsoluteError (beats, bpm, 0.01);
        }

        beginTest ("External clock: tempo with jitter, loss and recovery");
        {
            MidiClockEngine c;
            c.setSource (ClockSource::external);
            juce::Random r (7);
            const double interval = 60000.0 / (128.0 * 24.0);
            double beats = 0, nextClock = 0;
            int now = 0;
            for (; now < 10000; ++now)
            {
                while (nextClock <= now) { c.onClock (nextClock + r.nextDouble() * 2.0 - 1.0); nextClock += interval; }
                beats += c.advance (now).beatDelta;
            }
            expectWithinAbsoluteError (c.getBpm(), 128.0, 1.0);
            expect (c.isExternalPresent());
            expectWithinAbsoluteError (beats, 10.0 * 128.0 / 60.0, 0.2);

            for (; now < 12000; ++now) c.advance (now);
            expect (! c.isExternalPresent() && c.isExternalLost());
            expectWithinAbsoluteError (c.getBpm(), 128.0, 1.0, "keeps the last tempo");

            nextClock = now;
            double jump = 0;
            for (; now < 14000; ++now)
            {
                while (nextClock <= now) { c.onClock (nextClock); nextClock += 60000.0 / (90.0 * 24.0); }
                jump = juce::jmax (jump, c.advance (now).beatDelta);
            }
            expectWithinAbsoluteError (c.getBpm(), 90.0, 0.5);
            expect (jump < 0.1, "position does not jump when the clock returns");
        }

        beginTest ("Preset files: all operations and damaged input");
        {
            const auto dir = juce::File::createTempFile ("kp3presets");
            PresetManager pm (dir);
            using K = PresetManager::Kind;
            const juce::var data = json::Object().set ("a", 5);
            expect (pm.save (K::performance, "One/..\\*", data).wasOk());
            expectEquals (pm.list (K::performance).size(), 1);
            expect (pm.list (K::controller).isEmpty());
            const auto saved = pm.list (K::performance)[0];
            juce::var loaded;
            expect (pm.load (K::performance, saved, loaded).wasOk() && (int) loaded["a"] == 5);
            juce::String copy;
            expect (pm.duplicate (K::performance, saved, copy).wasOk() && copy != saved);
            expect (pm.rename (K::performance, copy, saved).failed(), "does not overwrite");
            expect (pm.rename (K::performance, copy, "Two").wasOk());
            const auto exported = dir.getChildFile ("export.json");
            expect (pm.exportFile (K::performance, "Two", exported).wasOk());
            expect (pm.importFile (K::controller, exported, copy).failed(), "wrong kind is refused");
            expect (pm.importFile (K::performance, exported, copy).wasOk());
            exported.replaceWithText ("{ broken");
            expect (pm.importFile (K::performance, exported, copy).failed());
            dir.deleteRecursively();
        }
    }
};
static EngineTests engineTests;
