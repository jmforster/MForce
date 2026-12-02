// Audition's window and transport: a variant read from its WAV and played on
// the Playback line, and what follows when it plays out.
#include "mforce/ui_control/audition.h"
#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include "mforce/render/wav_reader.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_control/sounds.h"

namespace mforce::ui {

namespace {

using Line = AudioAdapter::Line;

}  // namespace

void open_audition(Session& s) {
  s.audition.open = true;
  set_audition_target(s, s.audition.target);     // what was saved since is listed
}

void close_audition(Session& s) {
  stop_audition(s);                               // no window left to stop it from
  s.audition.open = false;
  s.audition.save = SaveBox{};
  s.audition.retiring.clear();
}

void set_retired_folder(Session& s, const std::string& folder) { s.audition.retired = folder; }

void play_variant(Session& s, int which) {
  Audition& a = s.audition;
  if (which < 0 || which >= int(a.wavs.size())) return;
  a.at = which;
  const std::string path = (std::filesystem::path(a.source) / a.wavs[std::size_t(which)]).string();
  Take t;
  if (!read_wav_16le_stereo(path, t.stereo, t.sampleRate)) {
    stop_audition(s);
    s.status = "Audition: could not read " + path;
    return;
  }
  t.frames = int(t.stereo.size() / 2);
  a.variant = std::move(t);
  s.runningPlain = nullptr;                       // whatever ran on the line is replaced
  s.audio.play(Line::Playback, std::make_unique<TakeSound>(a.variant, s.audio.sample_rate()));
  a.playing = true;
}

void play_audition(Session& s) {
  const Audition& a = s.audition;
  if (a.at < 0 && !a.wavs.empty()) play_variant(s, 0);
  else if (a.at >= 0) play_variant(s, a.at);
}

void stop_audition(Session& s) {
  if (!s.audition.playing) return;
  s.audition.playing = false;
  s.audio.play(Line::Playback, nullptr);
}

void repeat_variant(Session& s) { play_variant(s, s.audition.at); }

void next_variant(Session& s) {
  const Audition& a = s.audition;
  if (a.wavs.empty()) return;
  if (a.at + 1 >= int(a.wavs.size())) stop_audition(s);
  else play_variant(s, a.at + 1);
}

void previous_variant(Session& s) {
  if (s.audition.wavs.empty()) return;
  play_variant(s, std::max(0, s.audition.at - 1));
}

void set_auto_advance(Session& s, bool on) { s.audition.autoAdvance = on; }

void tick_audition(Session& s) {
  Audition& a = s.audition;
  if (!a.playing || s.audio.playing(Line::Playback) != nullptr) return;
  a.playing = false;                              // keep_up let go of the variant: it played out
  if (a.autoAdvance) next_variant(s);
}

void ask_save_variant(Session& s) {
  Audition& a = s.audition;
  a.save.resume = a.playing;
  stop_audition(s);                               // quiet while the name is chosen
  a.save.open = true;
  a.save.overwrite = false;
  a.save.words.clear();
  if (a.at >= 0) a.save.name = std::filesystem::path(a.wavs[std::size_t(a.at)]).stem().string();
}

void cancel_save_variant(Session& s) {
  const bool resume = s.audition.save.resume;
  s.audition.save.open = false;
  s.audition.save.words.clear();
  s.audition.save.resume = false;
  if (resume) repeat_variant(s);
}

}  // namespace mforce::ui
