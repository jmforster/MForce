#include "app_loop.h"
#include <string>
#include "mforce/ui_control/audition.h"
#include "mforce/ui_control/files.h"
#include "mforce/ui_control/generating.h"
#include "mforce/ui_control/midi.h"
#include "mforce/ui_control/playing.h"
#include "mforce/ui_control/unsaved.h"
#include "mforce/ui_control/watchdog.h"

namespace mforce::ui {

void run(AppWindow& window, Session& session, EditorViews& views, const Options& o) {
  std::string shownTitle;
  for (int frame = 0; o.frames < 0 || frame < o.frames; ++frame) {
    window.poll_events();
    if (window.close_requested()) {
      request_close(session);
      window.keep_open();
    }
    if (session.unsaved.closing) return;
    keep_up(session);
    tick_audition(session);
    watch_audio(session, window.now(), window.focused());
    pump_midi(session);
    window.begin_frame();
    views.draw(session);
    window.end_frame(frame + 1 == o.frames ? o.shot : std::string());
    run_requested(session);                         // a Generate asked for, once its frame is shown
    if (const std::string t = title(session); t != shownTitle) {
      window.set_title(t);
      shownTitle = t;
    }
  }
}

}  // namespace mforce::ui
