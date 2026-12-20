// Single-request helper for the optional stdio adapter. Runs outside the plugin.
// Input is one line of UTF-8 JSON. The caller supplies a fresh working directory.
#include "Core/AudioFiles.h"
#include "Core/Engine.h"
#include "Core/Project.h"
#include "Core/Slicer.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
using juce::var;
using juce::String;

void require (bool ok, const char* why)
{
    if (! ok) throw std::invalid_argument (why);
}

double number (const var& object, const char* name, double lo, double hi)
{
    const auto v = object[name];
    const double n = (double) v;
    if (! (v.isDouble() || v.isInt() || v.isInt64()) || ! std::isfinite (n) || n < lo || n > hi)
        throw std::invalid_argument (std::string ("Invalid value for ") + name);
    return n;
}

int integer (const var& object, const char* name, int lo, int hi)
{
    const auto& v = object[name];
    require (v.isInt() || v.isInt64(), "Expected an integer");
    return (int) number (object, name, lo, hi);
}

int division (const var& object)
{
    const int n = integer (object, "division", 4, 32);
    require (n == 4 || n == 8 || n == 16 || n == 32, "Invalid grid division");
    return n;
}

cs::SliceSettings settings (const var& s, double duration, double bpm)
{
    cs::SliceSettings result;
    const auto mode = s["mode"].toString();
    if      (mode == "transient") result.mode = cs::SliceMode::Transient;
    else if (mode == "rms")       result.mode = cs::SliceMode::Rms;
    else if (mode == "fixed")     result.mode = cs::SliceMode::Fixed;
    else if (mode == "grid")      result.mode = cs::SliceMode::Grid;
    else if (mode == "one_shot" || mode == "manual") result.mode = cs::SliceMode::OneShot;
    else throw std::invalid_argument ("Unknown slice mode");
    result.fixedCount = integer (s, "count", 1, cs::kMaxSlices);
    result.sensitivity = (float) number (s, "sensitivity", 0, 1);
    result.minGap = integer (s, "min_gap", 0, 4);
    result.gridBpm = bpm;
    result.gridDiv = division (s);
    result.rangeStart = number (s, "start_seconds", 0, duration);
    result.rangeEnd = number (s, "end_seconds", 0, duration);
    return result;
}

// A manual list pins edits to exact source frames without modifying the audio
// or adding a new enum value to saved plugin states. The last entry is exclusive.
cs::SliceResult manualCuts (const var& slicing, int frames)
{
    const auto* edges = slicing["boundaries"].getArray();
    require (edges && edges->size() >= 2 && edges->size() <= cs::kMaxSlices + 1,
             "Expected 2 to 289 boundaries");
    cs::SliceResult cuts;
    for (const auto& edge : *edges)
    {
        require ((edge.isInt() || edge.isInt64()) && (juce::int64) edge >= 0
                 && (juce::int64) edge <= frames, "Boundary outside file");
        const int at = (int) edge;
        require (cuts.starts.empty() || at - cuts.starts.back() >= cs::kMinSliceSamples,
                 "Boundaries must increase by at least 256 frames");
        cuts.starts.push_back (at);
    }
    cuts.end = cuts.starts.back();
    cuts.starts.pop_back();
    return cuts;
}

void setPattern (cs::Project& project, const var& request)
{
    auto& pat = project.pattern;
    pat.bars = integer (request, "bars", 1, 8);
    pat.division = division (request);
    const auto* cells = request["cells"].getArray();
    require (cells != nullptr && ! cells->isEmpty() && cells->size() <= cs::kMaxCells,
             "Supply 1 to 256 cells");
    const int last = (int) project.loops[0].starts.size() - 1;
    for (const auto& entry : *cells)
    {
        cs::Cell c;
        c.start = integer (entry, "step", 0, pat.totalSteps() - 1);
        c.length = integer (entry, "length", 1, pat.totalSteps() - c.start);
        require (pat.cells.empty() || c.start >= pat.cells.back().endStep(),
                 "Cells must be in step order and cannot overlap");
        c.gate = (float) number (entry, "gate", 0.05, 1);
        c.gainDb = (float) number (entry, "gain_db", -24, 12);
        c.pitch = integer (entry, "pitch", -24, 24);
        c.repeats = integer (entry, "repeats", 1, 8);
        c.fadeIn = (float) number (entry, "fade_in", 0, 1);
        c.fadeOut = (float) number (entry, "fade_out", 0, 1);
        require (entry["bus1"].isBool() && entry["bus2"].isBool(), "Invalid send switch");
        c.bus1 = (bool) entry["bus1"];
        c.bus2 = (bool) entry["bus2"];
        c.pid = (int) pat.pids.size();
        pat.pids.push_back ({ 0, integer (entry, "slice", 0, last) });
        pat.cells.push_back (c);
    }
}

var run (const var& request)
{
    require (request.isObject() && integer (request, "version", 1, 1) == 1, "Expected request version 1");
    const auto path = request["source"].toString();
    require (juce::File::isAbsolutePath (path), "Expected an absolute audio path");
    const auto sample = cs::readAudioFile (juce::File (path), (int) (cs::kMaxLoopSeconds * 192000));
    require (sample != nullptr, "Cannot decode input or length outside 512 frames to 120 seconds");
    const double sr = sample->sampleRate;
    require (sr >= 8000 && sr <= 192000, "Expected 8 to 192 kHz");
    const auto& slicing = request["slicing"];
    const double bpm = number (slicing, "bpm", 40, 240);
    const auto config = settings (slicing, sample->length() / sr, bpm);
    const int end = config.rangeEnd > 0 ? juce::roundToInt (config.rangeEnd * sr) : sample->length();
    require (end - juce::roundToInt (config.rangeStart * sr) >= cs::kMinSliceSamples,
             "Select at least 256 frames");
    const bool manual = slicing["mode"].toString() == "manual";
    const auto cuts = manual ? manualCuts (slicing, sample->length())
                             : cs::detectSlices (sample->audio, sr, config, bpm);
    const int count = (int) cuts.starts.size();
    auto boundary = [&] (int i) { return i == count ? cuts.end : cuts.starts[(size_t) i]; };
    var result (new juce::DynamicObject());
    auto& out = *result.getDynamicObject();
    out.setProperty ("version", 1);
    out.setProperty ("sample_rate", sr);
    out.setProperty ("slice_count", count);
    const auto op = request["op"].toString();
    if (op == "analyze")
    {
        juce::Array<var> edges;
        for (int i = 0; i <= count; ++i) edges.add (boundary (i));
        out.setProperty ("boundaries", edges);
        out.setProperty ("estimated_bpm", cs::estimateBpm (sample->length(), sr));
        return result;
    }

    juce::AudioBuffer<float> audio;
    if (op == "export")
    {
        const int i = integer (request, "slice", 0, count - 1);
        audio.setSize (2, boundary (i + 1) - boundary (i));
        for (int ch = 0; ch < 2; ++ch)
            audio.copyFrom (ch, 0, sample->audio, ch, boundary (i), audio.getNumSamples());
    }
    else if (op == "render")
    {
        auto project = cs::makeDefaultProject();
        auto& loop = project.loops[0];
        loop.source = sample;
        loop.id = 1;
        loop.stretch = false;
        loop.tempo = bpm;
        loop.slicing = config;
        loop.starts = cuts.starts;
        loop.end = cuts.end;
        setPattern (project, request);
        cs::Macros macros;
        macros.busReturn = { (float) number (request, "bus1_return", 0, 1),
                             (float) number (request, "bus2_return", 0, 1) };
        audio = cs::renderMix (project, macros, sr, bpm, 1, number (request, "tail_seconds", 0, 4));
    }
    else throw std::invalid_argument ("Unknown operation");

    const auto output = juce::File::getCurrentWorkingDirectory().getChildFile ("audio.wav");
    require (! output.exists(), "Output already exists");
    require (cs::writeWav (output, audio, sr), "Unable to write audio.wav");
    out.setProperty ("frames", audio.getNumSamples());
    out.setProperty ("peak", audio.getMagnitude (0, audio.getNumSamples()));
    return result;
}
}

int main()
{
    try
    {
        std::string line;
        require ((bool) std::getline (std::cin, line) && line.size() <= 262144, "Invalid request size");
        const auto result = run (juce::JSON::parse (juce::String::fromUTF8 (line.c_str())));
        std::cout << juce::JSON::toString (result, true).toStdString() << std::endl;
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}
