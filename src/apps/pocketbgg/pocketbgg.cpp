#include "pocketbgg.h"

#include <Arduino.h>

#include <esp_mac.h>
#include <esp_random.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "core/clock.h"
#include "core/download.h"
#include "core/graphics.h"
#include "core/network.h"
#include "core/storage.h"
#include "core/text.h"
#include "pocketbgg_ca.h"
#include "pocketbgg_collection.h"
#include "pocketbgg_config.h"
#include "pocketbgg_filter.h"
#include "pocketbgg_icon.h"
#include "pocketbgg_image.h"
#include "pocketbgg_insights.h"
#include "pocketbgg_insights_screen.h"
#include "pocketbgg_plays.h"
#include "pocketbgg_queue.h"
#include "pocketbgg_list.h"
#include "pocketbgg_logplay.h"
#include "pocketbgg_logsave.h"
#include "pocketbgg_regulars.h"
#include "pocketbgg_save.h"
#include "pocketbgg_thumbs.h"
#include "ui/keyboard.h"
#include "ui/ui.h"

namespace bgg = pocketbgg;

namespace {

// The list: a caption line saying how many games and which page this is, then one row per
// game (the name, wrapped, and a line under it with the plays, status and last-played date),
// then a status line and FILTER, RANDOM, STATS and SYNC along the bottom. The Up and Down buttons
// turn the pages. STATS opens the insights, worked out from the plays the last sync kept
// (pocketbgg_insights_screen.h). The details: the same caption with which game this is, the game's cover, the name
// large, the year, plays and status, players and time, and the date last played; Up and Down
// step through the games. LOG PLAY on the details opens a screen to log a play of that game:
// the date, then the regulars and anyone added, each with a PLAYED and a WON box. UPLOAD beside
// it opens the screen for the BGG login, and later for sending the plays. VIEW there lists the
// plays waiting, where one can be chosen to EDIT, on the LOG PLAY screen, or DELETE.
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;

constexpr int CAPTION_TOP = ui::CONTENT_TOP;
constexpr int CAPTION_HEIGHT = 24;
constexpr int LIST_TOP = CAPTION_TOP + CAPTION_HEIGHT + 8;

constexpr Font NAME_FONT = Font::Size20;
constexpr Font META_FONT = Font::Size14;
constexpr int ROW_INSET = 14;  // the text's distance from the row's outline, at the sides
constexpr int ROW_PAD_TOP = 6;
constexpr int ROW_PAD_BOTTOM = 8;
constexpr int NAME_WIDTH = INNER_WIDTH - 2 * ROW_INSET;
constexpr int META_HEIGHT = 26;

// The bottom row holds the actions, FILTER, RANDOM, STATS and SYNC. The status line above it says
// how the last sync went.
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int BUTTON_WIDTH = (INNER_WIDTH - 3 * GAP) / 4;
constexpr int FILTER_LEFT = MARGIN;
constexpr int RANDOM_LEFT = FILTER_LEFT + BUTTON_WIDTH + GAP;
constexpr int STATS_LEFT = RANDOM_LEFT + BUTTON_WIDTH + GAP;
constexpr int SYNC_LEFT = STATS_LEFT + BUTTON_WIDTH + GAP;
constexpr int STATUS_HEIGHT = 24;
constexpr int STATUS_TOP = BUTTON_TOP - 6 - STATUS_HEIGHT;
constexpr int LIST_BOTTOM = STATUS_TOP - 6;
constexpr int LIST_ROOM = LIST_BOTTOM - LIST_TOP;

// A sync downloads the whole collection, every status and expansions too, with stats for the
// player counts and play time. It's signed in with the token, over a connection whose
// certificate must lead to BGG's root.
constexpr const char* COLLECTION_URL = "https://boardgamegeek.com/xmlapi2/collection?stats=1&username=";
// BGG first answers 202, "queued", while it gathers a collection, so the app asks again after a
// wait. One retry has been enough so far; six covers a busy day.
constexpr uint32_t RETRY_WAIT_MS = 5000;
constexpr int MAX_ATTEMPTS = 6;
// The answer goes to PSRAM: malloc puts anything over 4 KB there. 203 games came to 274 KB, so
// this reserves room for more and stops at 1 MB, about 750 games.
constexpr size_t EXPECTED_ANSWER_BYTES = 384 * 1024;
constexpr size_t MAX_ANSWER_BYTES = 1024 * 1024;
constexpr size_t PROGRESS_STEP_BYTES = 64 * 1024;  // a redraw each time this much more has come

// After the collection, every page of plays, for each game's last-played date: 100 plays a page,
// about 63 KB, with RETRY_WAIT_MS between pages, as BGG asks of its users.
constexpr const char* PLAYS_URL = "https://boardgamegeek.com/xmlapi2/plays?username=";
constexpr size_t EXPECTED_PAGE_BYTES = 96 * 1024;

// The filter screen: a row for each status, then played only, the player count and the order.
// Eleven rows of 52 with gaps of 4 fit between the caption and the bottom margin.
constexpr int FILTER_ROW_HEIGHT = 52;
constexpr int FILTER_ROWS = bgg::kStatusCount + 3;
constexpr int PLAYED_ROW = bgg::kStatusCount;
constexpr int PLAYERS_ROW = bgg::kStatusCount + 1;
constexpr int ORDER_ROW = bgg::kStatusCount + 2;
constexpr int BOX = 28;  // the on/off box at a row's right
static_assert(LIST_TOP + FILTER_ROWS * (FILTER_ROW_HEIGHT + ui::ROW_GAP) - ui::ROW_GAP <= SCREEN_HEIGHT - MARGIN,
              "the filter rows must fit above the bottom margin");

int filterRowTop(int row) { return LIST_TOP + row * (FILTER_ROW_HEIGHT + ui::ROW_GAP); }

constexpr int THUMB = 216;  // BGG's thumbnails are up to 200 x 150, so this leaves a border
constexpr int THUMB_LEFT = (SCREEN_WIDTH - THUMB) / 2;
constexpr int THUMB_TOP = LIST_TOP;
constexpr int DETAIL_NAME_TOP = THUMB_TOP + THUMB + 2 * GAP;
constexpr int PICTURE_BOX = 200;  // the picture fits inside this, in the middle of the box

// Last in a sync, each game's cover from BGG's image server, a CDN: no token, so no pause
// between them as the XML API asks. Its certificate must lead to Amazon's root all the same, so
// nothing else can hand the decoder a file. A cover is about 10 KB.
constexpr size_t EXPECTED_COVER_BYTES = 32 * 1024;
// The list's status line is redrawn this often while covers come, not after every one.
constexpr uint32_t COVER_PROGRESS_MS = 10000;
// Covers that got no answer at all, one after another, mean Wi-Fi has gone: stop rather than try
// every other game.
constexpr int MAX_COVERS_UNANSWERED = 5;

// The LOG PLAY screen: the game's name in up to two lines, the date between < and >, a line
// labelling the boxes, then a row per player, paged by Up and Down, above a status line and
// + PLAYER and SAVE.
constexpr int LOG_ROW_HEIGHT = 52;
constexpr int LOG_HEAD_HEIGHT = 20;
constexpr int DATE_BUTTON = 64;          // the width of < and >
constexpr int WON_COLUMN = 72;           // a row's right end: its WON box, and where a tap marks a win
constexpr int PLAYED_COLUMN = 88;        // the PLAYED box's column, left of WON
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;
// VIEW, under the upload screen's "3 PLAYS WAITING", opens the list of them.
constexpr int VIEW_WIDTH = 160;
constexpr int VIEW_LEFT = (SCREEN_WIDTH - VIEW_WIDTH) / 2;
constexpr size_t MAX_CANDIDATES = 2 * bgg::kMaxPlayers;  // the regulars and anyone added

// BGG's login answer sets about eight cookies, some twice to delete old copies: a few hundred
// bytes each at most.
constexpr size_t SET_COOKIE_BYTES = 4096;
// UPLOAD sends one play at a time, with a pause between, so as not to hammer BGG's website.
constexpr uint32_t UPLOAD_PAUSE_MS = 2000;

struct LogLayout {
  int nameTop;
  int dateTop;
  int headTop;
  int rowsTop;
  int rowsPerPage;
};

// Drawing and tapping both read this, so they can't drift apart.
LogLayout logLayout() {
  LogLayout layout{};
  layout.nameTop = LIST_TOP;
  layout.dateTop = layout.nameTop + 2 * lineHeight(Font::Size20) + GAP;
  layout.headTop = layout.dateTop + ui::PILL_HEIGHT + GAP;
  layout.rowsTop = layout.headTop + LOG_HEAD_HEIGHT + ui::ROW_GAP;
  layout.rowsPerPage = (LIST_BOTTOM - layout.rowsTop + ui::ROW_GAP) / (LOG_ROW_HEIGHT + ui::ROW_GAP);
  return layout;
}

int rowHeight(const bgg::Game& game) {
  return ROW_PAD_TOP + wrappedHeight(NAME_FONT, NAME_WIDTH, game.name.c_str()) + META_HEIGHT + ROW_PAD_BOTTOM;
}

class PocketBgg final : public App {
 public:
  const char* name() const override { return "POCKETBGG"; }
  const uint8_t* icon() const override { return pocketbggIcon::APP; }

  void open() override {
    // So the player can see where config.txt goes when the card is in a PC. Only the folder:
    // the file is theirs to write.
    if (storage::ready()) storage::ensureFolder(bgg::kConfigFolder);
    if (loaded_) return;
    loaded_ = true;
    loadFilter();
    loadQueue();
    showGames({});  // one empty page until a list is loaded or synced, so there's always a page 1
    loadList();
  }

  TapResult onTap(int x, int y) override {
    if (view_ == View::Filters) return tapFilters(x, y);
    if (view_ == View::LogPlay) return tapLog(x, y);
    if (view_ == View::PlayerName) return tapName(x, y);
    if (view_ == View::Upload) return tapUpload(x, y);
    if (view_ == View::Password) return tapPassword(x, y);
    if (view_ == View::Insights) return tapInsights(x, y);
    if (view_ == View::Queue) return tapQueue(x, y);
    if (ui::isOnBack(x, y)) {
      if (view_ == View::Details) {
        // Back to the page holding the game shown last, which Up and Down may have moved on
        // from the one tapped. Dates that came in meanwhile may have changed the order, so it's
        // found again by its place in games_.
        const int game = visible_[selected_];
        if (needsRefresh_) applyFilter();
        view_ = View::List;
        for (int row = 0; row < static_cast<int>(visible_.size()); row++) {
          if (visible_[row] == game) page_ = bgg::pageOf(pages_, row);
        }
        return TapResult::RedrawFull;
      }
      // A login or a play takes seconds, and is left to finish. Between plays, the upload stops.
      if (login_ == Login::Sending || upload_ == Upload::Sending) return TapResult::Nothing;
      if (upload_ == Upload::Waiting) endUpload(Upload::Stopped);
      // A download has to stop before the radio can go off, so the first BACK asks it to, and
      // the app stays until it has.
      if (sync_ == Sync::Downloading || sync_ == Sync::Stopping) {
        if (sync_ == Sync::Stopping) return TapResult::Nothing;
        download::requestCancel();
        sync_ = Sync::Stopping;
        return TapResult::Redraw;
      }
      stopSync();
      return TapResult::Leave;
    }
    if (view_ == View::Details) {
      if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return openLog(games_[visible_[selected_]]);
      if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return openUpload();
      return TapResult::Nothing;
    }

    if (ui::isInBox(x, y, SYNC_LEFT, BUTTON_TOP, BUTTON_WIDTH, ui::PILL_HEIGHT)) return startSync();
    if (ui::isInBox(x, y, FILTER_LEFT, BUTTON_TOP, BUTTON_WIDTH, ui::PILL_HEIGHT)) {
      if (games_.empty()) return TapResult::Nothing;
      view_ = View::Filters;
      return TapResult::RedrawFull;
    }
    if (ui::isInBox(x, y, RANDOM_LEFT, BUTTON_TOP, BUTTON_WIDTH, ui::PILL_HEIGHT)) return pickRandom();
    if (ui::isInBox(x, y, STATS_LEFT, BUTTON_TOP, BUTTON_WIDTH, ui::PILL_HEIGHT)) return openInsights();

    for (int row = firstRow(); row < endRow(); row++) {
      if (ui::isInBox(x, y, MARGIN, rowTop(row), INNER_WIDTH, heights_[row])) {
        selected_ = row;
        view_ = View::Details;
        loadCover(games_[visible_[row]]);
        return TapResult::RedrawFull;
      }
    }
    return TapResult::Nothing;
  }

  // Up and Down turn the list's pages, and on a game's details step to the game before or
  // after it in the list as it's shown. Both wrap around, from the last to the first and back.
  TapResult onUpPressed() override { return step(-1); }
  TapResult onDownPressed() override { return step(1); }

  void draw(uint8_t* frame) override {
    // The keyboard is a whole screen, with its own BACK.
    if (view_ == View::PlayerName || view_ == View::Password) {
      keyboard::draw(frame);
      return;
    }
    if (view_ == View::Insights) {
      char page[16];
      std::snprintf(page, sizeof(page), "%d/%d", insightsPage_ + 1, bgg::kInsightsPages);
      ui::drawBand(frame, "STATS", page, true);
      drawInsights(frame);
      return;
    }
    ui::drawBand(frame, name(), nullptr, true);
    switch (view_) {
      case View::List:
        drawList(frame);
        break;
      case View::Details:
        drawDetails(frame, games_[visible_[selected_]]);
        break;
      case View::Filters:
        drawFilters(frame);
        break;
      case View::LogPlay:
        drawLog(frame);
        break;
      case View::Upload:
        drawUpload(frame);
        break;
      case View::Queue:
        drawQueue(frame);
        break;
      case View::PlayerName:
      case View::Password:
      case View::Insights:
        break;
    }
  }

  // Watches the download, which runs in its own task, waits out BGG's 202s, and reads the
  // collection once it has come. Called every loop while the app is on screen; true asks for a
  // redraw.
  bool update() override {
    if (login_ == Login::Sending) return checkLogin();
    if (upload_ == Upload::Sending) return checkUpload();
    if (upload_ == Upload::Waiting) {
      if (millis() - waitStartMs_ < UPLOAD_PAUSE_MS) return false;
      sendPlay();
      return true;
    }
    if (sync_ == Sync::Waiting) {
      if (millis() - waitStartMs_ < RETRY_WAIT_MS) return false;
      startAttempt();
      return true;
    }
    if (sync_ != Sync::Downloading && sync_ != Sync::Stopping) return false;
    if (download::state() == download::State::Running) {
      // The task counts what has come, as answer_ itself belongs to it until it ends.
      const size_t received = received_.load();
      if (received < shownBytes_ + PROGRESS_STEP_BYTES) return false;
      shownBytes_ = received;
      return true;
    }

    if (sync_ == Sync::Stopping) {
      finishSync(Sync::Never);
      return true;
    }
    if (phase_ == Phase::Covers) return readCover();
    status_ = download::httpStatus();
    Serial.printf("PocketBGG: attempt %d, HTTP %d, %u bytes\n", attempt_, status_, static_cast<unsigned>(answer_.size()));
    if (status_ == 202) {
      if (attempt_ >= MAX_ATTEMPTS) {
        finishSync(Sync::StillQueued);
      } else {
        sync_ = Sync::Waiting;
        waitingForBgg_ = true;
        waitStartMs_ = millis();
      }
      return true;
    }
    if (status_ == 401 || status_ == 403) {
      finishSync(Sync::TokenRefused);
    } else if (status_ == 200) {
      if (phase_ == Phase::Plays) {
        readPlaysPage();
      } else {
        readCollection();
      }
    } else {
      finishSync(Sync::Failed);
    }
    return true;
  }

  // While it works, the idle timer waits: a sleep would cut the radio mid-download.
  bool busy() const override {
    return sync_ == Sync::Waiting || sync_ == Sync::Downloading || sync_ == Sync::Stopping || login_ == Login::Sending ||
           upload_ == Upload::Sending || upload_ == Upload::Waiting;
  }

  // Back from the Wi-Fi screen, which closes by itself once it joins.
  void onWifiClosed() override {
    if (upload_ == Upload::Joining) {
      if (network::state() == network::State::Connected) {
        sendPlay();
      } else {
        endUpload(Upload::NoWifi);
      }
      return;
    }
    if (login_ == Login::Joining) {
      if (network::state() == network::State::Connected) {
        sendLogin();
      } else {
        endLogin(Login::NoWifi);
      }
      return;
    }
    if (sync_ != Sync::Joining) return;
    if (network::state() == network::State::Connected) {
      startWork();
    } else {
      // BACK during a join leaves the radio still trying, so stop it.
      network::turnOff();
      sync_ = Sync::NoWifi;
    }
  }

  bool saveFailed() const override { return saveFailed_ || filterSaveFailed_ || queueSaveFailed_; }
  void retrySave() override {
    if (saveFailed_) saveList();
    if (filterSaveFailed_) saveFilter();
    if (queueSaveFailed_) saveQueue();
  }

 private:
  int pageCount() const { return static_cast<int>(pages_.size()); }
  int firstRow() const { return pages_[page_]; }
  int endRow() const { return page_ + 1 < pageCount() ? pages_[page_ + 1] : static_cast<int>(visible_.size()); }

  enum class View { List, Details, Filters, LogPlay, PlayerName, Upload, Password, Insights, Queue };
  enum class Phase { Collection, Plays, Covers };

  // A new collection, shown through the filter.
  void showGames(std::vector<bgg::Game> games) {
    games_ = std::move(games);
    applyFilter();
  }

  // The games the filter lets through, each row measured once, then split into pages, back on
  // the first. Rows count positions in visible_, which point into games_.
  void applyFilter() {
    needsRefresh_ = false;
    visible_ = bgg::visibleGames(games_, filter_);
    heights_.clear();
    for (const int i : visible_) heights_.push_back(rowHeight(games_[i]));
    pages_ = bgg::paginate(heights_, LIST_ROOM, ui::ROW_GAP);
    page_ = 0;
    selected_ = -1;
    // A sync can bring a new list while a play is being logged. That screen holds its own copy of
    // the game, so it stays, and leaving it goes to the list.
    if (view_ == View::Details || view_ == View::Filters) view_ = View::List;
  }

  // --- Logging a play ---

  struct Candidate {
    std::string name;
    std::string username;  // their BGG account, or empty
    bool playing = false;
    bool won = false;
  };

  // LOG PLAY on a game's details: today's date, and the regulars from the last sync, none ticked.
  TapResult openLog(const bgg::Game& game) {
    editing_ = -1;
    logGameId_ = game.id;
    logGameName_ = game.name;
    setToday();
    candidates_.clear();
    for (const bgg::Regular& r : loadRegulars()) candidates_.push_back(Candidate{r.name, r.username, false, false});
    logPage_ = 0;
    logMessage_ = nullptr;
    view_ = View::LogPlay;
    return TapResult::RedrawFull;
  }

  // Today in the time zone chosen in Settings. Without the clock, the day of the last sync, with
  // no limit on stepping forward, as today isn't known.
  void setToday() {
    todayKnown_ = wallClock::isSet();
    time_t now = todayKnown_ ? std::time(nullptr) : static_cast<time_t>(syncedAt_);
    tm local{};
    localtime_r(&now, &local);
    logYear_ = local.tm_year + 1900;
    logMonth_ = local.tm_mon + 1;
    logDay_ = local.tm_mday;
    if (!bgg::validDate(logYear_, logMonth_, logDay_)) {
      logYear_ = 2026;
      logMonth_ = 1;
      logDay_ = 1;
      todayKnown_ = false;
    }
    todayNumber_ = bgg::dateNumber(logYear_, logMonth_, logDay_);
  }

  std::vector<bgg::Regular> loadRegulars() const {
    std::vector<bgg::Regular> regulars;
    if (!storage::ready()) return regulars;
    size_t size = 0;
    const storage::Blob blob = storage::loadBlob(bgg::kRegularsSave, size);
    if (blob && !bgg::unpackRegulars(blob.get(), size, regulars)) Serial.println("PocketBGG: ignoring the saved regulars");
    return regulars;
  }

  // Once every page of plays has been read: a sync stopped partway keeps the last full count.
  void saveRegulars() {
    if (!storage::ready()) return;
    const std::vector<bgg::Regular> regulars = bgg::topRegulars(playerCounts_);
    std::vector<uint8_t> bytes;
    if (!bgg::packRegulars(regulars, bytes) || !storage::saveBlob(bgg::kRegularsSave, bytes.data(), bytes.size())) {
      Serial.println("PocketBGG: the regulars couldn't be saved");
      return;
    }
    Serial.printf("PocketBGG: %u regulars saved, of %u people in the plays\n", static_cast<unsigned>(regulars.size()),
                  static_cast<unsigned>(playerCounts_.size()));
  }

  // Every play, once every page has been read, for STATS. A sync stopped partway keeps the last
  // whole history, as the regulars do. About 35 KB for 3,400 plays.
  void saveHistory() {
    if (!storage::ready()) return;
    const uint32_t startMs = millis();
    std::vector<uint8_t> bytes;
    bgg::packHistory(history_.history(), bytes);
    const bool saved = storage::saveBlob(bgg::kHistorySave, bytes.data(), bytes.size());
    Serial.printf("PocketBGG: %u plays kept for STATS, %u bytes, %s in %u ms\n",
                  static_cast<unsigned>(history_.history().plays.size()), static_cast<unsigned>(bytes.size()),
                  saved ? "saved" : "NOT SAVED", static_cast<unsigned>(millis() - startMs));
    history_.clear();
  }

  // --- STATS ---

  // Reads the plays the last whole sync kept, and opens on this year, or the latest year with
  // plays when the clock isn't set or this year has none yet.
  TapResult openInsights() {
    const uint32_t startMs = millis();
    insightsLoaded_ = false;
    shownHistory_ = bgg::PlayHistory();
    if (storage::ready()) {
      size_t size = 0;
      const storage::Blob blob = storage::loadBlob(bgg::kHistorySave, size);
      if (blob) {
        insightsLoaded_ = bgg::unpackHistory(blob.get(), size, shownHistory_);
        if (!insightsLoaded_) Serial.println("PocketBGG: ignoring the saved plays, which couldn't be read");
      }
    }
    periods_ = bgg::historyYears(shownHistory_);
    periods_.insert(periods_.begin(), bgg::kAllTime);
    period_ = static_cast<int>(periods_.size()) - 1;  // the latest year, or all time with none
    if (wallClock::isSet()) {
      const time_t now = std::time(nullptr);
      tm local{};
      localtime_r(&now, &local);
      for (int i = 1; i < static_cast<int>(periods_.size()); i++) {
        if (periods_[i] == local.tm_year + 1900) period_ = i;
      }
    }
    insightsPage_ = 0;
    computeShown();
    Serial.printf("PocketBGG: STATS for %u plays in %u ms\n", static_cast<unsigned>(shownHistory_.plays.size()),
                  static_cast<unsigned>(millis() - startMs));
    view_ = View::Insights;
    return TapResult::RedrawFull;
  }

  void computeShown() { insights_ = bgg::computeInsights(shownHistory_, periods_[period_], games_); }

  TapResult tapInsights(int x, int y) {
    if (ui::isOnBack(x, y)) {
      // Done with them: the history and figures go, and come back from the card next time.
      shownHistory_ = bgg::PlayHistory();
      insights_ = bgg::Insights();
      view_ = View::List;
      return TapResult::RedrawFull;
    }
    int page = 0;
    switch (bgg::insightsTapAt(x, y, page)) {
      case bgg::InsightsTap::Earlier:
        if (period_ == 0) return TapResult::Nothing;
        period_--;
        computeShown();
        return TapResult::Redraw;
      case bgg::InsightsTap::Later:
        if (period_ + 1 >= static_cast<int>(periods_.size())) return TapResult::Nothing;
        period_++;
        computeShown();
        return TapResult::Redraw;
      case bgg::InsightsTap::Page:
        if (page == insightsPage_) return TapResult::Nothing;
        insightsPage_ = page;
        return TapResult::Redraw;
      case bgg::InsightsTap::Nothing:
        break;
    }
    return TapResult::Nothing;
  }

  void drawInsights(uint8_t* frame) const {
    char period[16];
    if (periods_[period_] == bgg::kAllTime) {
      std::snprintf(period, sizeof(period), "ALL TIME");
    } else {
      std::snprintf(period, sizeof(period), "%d", periods_[period_]);
    }
    bgg::InsightsModel model;
    model.insights = insightsLoaded_ ? &insights_ : nullptr;
    model.period = period;
    model.canEarlier = insightsLoaded_ && period_ > 0;
    model.canLater = insightsLoaded_ && period_ + 1 < static_cast<int>(periods_.size());
    model.page = insightsPage_;
    bgg::drawInsights(frame, model);
  }

  void loadQueue() {
    if (!storage::ready()) return;
    size_t size = 0;
    const storage::Blob blob = storage::loadBlob(bgg::kQueueSave, size);
    if (blob && !bgg::unpackQueue(blob.get(), size, queue_)) Serial.println("PocketBGG: ignoring the saved queue, which couldn't be read");
    if (!queue_.empty()) Serial.printf("PocketBGG: %u plays waiting to upload\n", static_cast<unsigned>(queue_.size()));
  }

  // On every change, as the save rules ask: a play saved here survives a flat battery.
  void saveQueue() {
    if (!storage::ready()) {
      queueSaveFailed_ = true;
      return;
    }
    std::vector<uint8_t> bytes;
    queueSaveFailed_ = !bgg::packQueue(queue_, bytes) || !storage::saveBlob(bgg::kQueueSave, bytes.data(), bytes.size());
    Serial.printf("PocketBGG: %u plays waiting, saved%s\n", static_cast<unsigned>(queue_.size()), queueSaveFailed_ ? " FAILED" : "");
  }

  int logPageCount() const {
    const int perPage = logLayout().rowsPerPage;
    const int count = static_cast<int>(candidates_.size());
    return count == 0 ? 1 : (count + perPage - 1) / perPage;
  }

  int playingCount() const {
    int count = 0;
    for (const Candidate& c : candidates_) count += c.playing ? 1 : 0;
    return count;
  }

  bool atToday() const { return todayKnown_ && bgg::dateNumber(logYear_, logMonth_, logDay_) >= todayNumber_; }
  bool atFirstDay() const { return logYear_ == 2000 && logMonth_ == 1 && logDay_ == 1; }
  bool canSave() const {
    const int playing = playingCount();
    return playing > 0 && playing <= static_cast<int>(bgg::kMaxPlayers);
  }

  TapResult tapLog(int x, int y) {
    const LogLayout layout = logLayout();
    if (ui::isOnBack(x, y)) return leaveLog();
    logMessage_ = nullptr;

    if (ui::isInBox(x, y, MARGIN, layout.dateTop, DATE_BUTTON, ui::PILL_HEIGHT)) {
      if (atFirstDay()) return TapResult::Nothing;
      bgg::addDays(logYear_, logMonth_, logDay_, -1);
      return TapResult::Redraw;
    }
    if (ui::isInBox(x, y, MARGIN + INNER_WIDTH - DATE_BUTTON, layout.dateTop, DATE_BUTTON, ui::PILL_HEIGHT)) {
      if (atToday()) return TapResult::Nothing;
      bgg::addDays(logYear_, logMonth_, logDay_, 1);
      return TapResult::Redraw;
    }

    const int first = logPage_ * layout.rowsPerPage;
    const int end = std::min(first + layout.rowsPerPage, static_cast<int>(candidates_.size()));
    for (int i = first; i < end; i++) {
      const int top = layout.rowsTop + (i - first) * (LOG_ROW_HEIGHT + ui::ROW_GAP);
      if (!ui::isInBox(x, y, MARGIN, top, INNER_WIDTH, LOG_ROW_HEIGHT)) continue;
      Candidate& c = candidates_[i];
      if (x >= MARGIN + INNER_WIDTH - WON_COLUMN) {
        // A win counts only for someone who played, so marking one ticks PLAYED too.
        c.won = !c.won;
        if (c.won) c.playing = true;
      } else {
        c.playing = !c.playing;
        if (!c.playing) c.won = false;
      }
      return TapResult::Redraw;
    }

    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
      if (candidates_.size() >= MAX_CANDIDATES) return TapResult::Nothing;
      keyboard::Options options;
      options.minLength = 1;
      options.maxLength = static_cast<int>(bgg::kMaxPlayerName);
      options.action = "ADD";
      options.hint = nullptr;
      keyboard::begin("PLAYER'S NAME", options);
      view_ = View::PlayerName;
      return TapResult::RedrawFull;
    }
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return saveLog();
    return TapResult::Nothing;
  }

  // BACK, or after SAVE: to the game's details, or the list if a sync has replaced it meanwhile.
  // An edit goes back to the plays waiting.
  TapResult leaveLog() {
    candidates_.clear();
    if (editing_ >= 0) {
      editing_ = -1;
      view_ = View::Queue;
      return TapResult::RedrawFull;
    }
    view_ = selected_ >= 0 ? View::Details : View::List;
    if (view_ == View::List && needsRefresh_) applyFilter();
    return TapResult::RedrawFull;
  }

  // SAVE: the play joins the queue on the card at once, so it's kept with no Wi-Fi.
  TapResult saveLog() {
    if (!canSave()) {
      logMessage_ = playingCount() == 0 ? "TICK WHO PLAYED FIRST" : "AT MOST 12 PLAYERS";
      return TapResult::Redraw;
    }
    if (editing_ < 0 && queue_.size() >= bgg::kMaxQueued) {
      logMessage_ = "50 PLAYS WAITING ALREADY: UPLOAD FIRST";
      return TapResult::Redraw;
    }
    bgg::PlayLog play;
    play.gameId = logGameId_;
    play.year = logYear_;
    play.month = logMonth_;
    play.day = logDay_;
    for (const Candidate& c : candidates_) {
      if (c.playing) play.players.push_back(bgg::LoggedPlayer{c.name, c.username, c.won});
    }
    if (!bgg::validPlay(play)) {
      logMessage_ = "THIS PLAY CAN'T BE SAVED";
      return TapResult::Redraw;
    }
    if (editing_ >= 0) {
      // An upload can't have started meanwhile: it starts only from the upload screen.
      if (!bgg::replaceQueued(queue_, static_cast<size_t>(editing_), play)) {
        logMessage_ = "THIS PLAY CAN'T BE SAVED";
        return TapResult::Redraw;
      }
      saveQueue();
      Serial.printf("PocketBGG: waiting play %d edited: %04d-%02d-%02d, %u players\n", editing_ + 1, logYear_, logMonth_, logDay_,
                    static_cast<unsigned>(play.players.size()));
      return leaveLog();
    }
    queue_.push_back(std::move(play));
    saveQueue();
    Serial.printf("PocketBGG: play of game %u on %04d-%02d-%02d, %u players, queued\n", static_cast<unsigned>(logGameId_), logYear_,
                  logMonth_, logDay_, static_cast<unsigned>(queue_.back().players.size()));
    return leaveLog();
  }

  TapResult tapName(int x, int y) {
    switch (keyboard::onTap(x, y)) {
      case keyboard::Event::None:
        return TapResult::Nothing;
      case keyboard::Event::Changed:
        return TapResult::Redraw;
      case keyboard::Event::Back:
        view_ = View::LogPlay;
        return TapResult::RedrawFull;
      case keyboard::Event::Join:
        break;
    }
    // ADD: someone already on the list is ticked rather than added twice.
    std::string name = keyboard::text();
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    if (name.empty()) return TapResult::Nothing;
    int at = -1;
    for (int i = 0; i < static_cast<int>(candidates_.size()); i++) {
      if (strcasecmp(candidates_[i].name.c_str(), name.c_str()) == 0) at = i;
    }
    if (at < 0) {
      candidates_.push_back(Candidate{name, "", true, false});
      at = static_cast<int>(candidates_.size()) - 1;
    } else {
      candidates_[at].playing = true;
    }
    logPage_ = at / logLayout().rowsPerPage;
    view_ = View::LogPlay;
    return TapResult::RedrawFull;
  }

  // "3 DEC 2026".
  void logDateText(char* out, size_t size) const {
    static const char* const MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    std::snprintf(out, size, "%d %s %d", logDay_, MONTHS[(logMonth_ - 1) % 12], logYear_);
  }

  void drawLog(uint8_t* frame) const {
    const LogLayout layout = logLayout();
    ui::drawTextLeft(frame, Font::Size14, MARGIN, CAPTION_TOP, CAPTION_HEIGHT, editing_ >= 0 ? "EDIT A PLAY" : "LOG A PLAY");
    if (logPageCount() > 1) {
      char page[24];
      std::snprintf(page, sizeof(page), "PAGE %d OF %d", logPage_ + 1, logPageCount());
      const int width = textWidth(Font::Size14, page);
      ui::drawTextLeft(frame, Font::Size14, MARGIN + INNER_WIDTH - width, CAPTION_TOP, CAPTION_HEIGHT, page);
    }

    // The game's name in two lines at most, in the smaller cut if it needs it, never cut short.
    const int nameRoom = 2 * lineHeight(Font::Size20);
    const Font nameFont = wrappedHeight(Font::Size20, INNER_WIDTH, logGameName_.c_str()) <= nameRoom ? Font::Size20 : Font::Size14;
    const int nameHeight = wrappedHeight(nameFont, INNER_WIDTH, logGameName_.c_str());
    drawWrapped(frame, nameFont, MARGIN, layout.nameTop + std::max(0, (nameRoom - nameHeight) / 2), INNER_WIDTH,
                logGameName_.c_str(), Align::Center);

    // The date, between a step back and a step on. Forward stops at today.
    if (atFirstDay()) {
      ui::drawDimmedPill(frame, MARGIN, layout.dateTop, DATE_BUTTON, "<");
    } else {
      ui::drawPill(frame, MARGIN, layout.dateTop, DATE_BUTTON, "<", false);
    }
    const int nextLeft = MARGIN + INNER_WIDTH - DATE_BUTTON;
    if (atToday()) {
      ui::drawDimmedPill(frame, nextLeft, layout.dateTop, DATE_BUTTON, ">");
    } else {
      ui::drawPill(frame, nextLeft, layout.dateTop, DATE_BUTTON, ">", false);
    }
    char date[40];
    logDateText(date, sizeof(date));
    drawTextInBox(frame, Font::Size20, MARGIN + DATE_BUTTON, layout.dateTop, INNER_WIDTH - 2 * DATE_BUTTON, ui::PILL_HEIGHT, date);

    // The boxes' labels, over their columns.
    const int wonLeft = MARGIN + INNER_WIDTH - WON_COLUMN;
    const int playedLeft = wonLeft - PLAYED_COLUMN;
    ui::drawTextLeft(frame, Font::Size14, MARGIN + ROW_INSET, layout.headTop, LOG_HEAD_HEIGHT, "WHO PLAYED");
    drawTextInBox(frame, Font::Size10, playedLeft, layout.headTop, PLAYED_COLUMN, LOG_HEAD_HEIGHT, "PLAYED");
    drawTextInBox(frame, Font::Size10, wonLeft, layout.headTop, WON_COLUMN, LOG_HEAD_HEIGHT, "WON");

    if (candidates_.empty()) {
      const char* text = "NO PLAYERS YET.\n\nTAP + PLAYER TO ADD ONE. A SYNC FILLS THIS WITH THE PEOPLE YOU PLAY WITH MOST.";
      const int room = LIST_BOTTOM - layout.rowsTop;
      const int height = wrappedHeight(Font::Size20, INNER_WIDTH, text);
      drawWrapped(frame, Font::Size20, MARGIN, layout.rowsTop + (room - height) / 2, INNER_WIDTH, text, Align::Center);
    }
    const int first = logPage_ * layout.rowsPerPage;
    const int end = std::min(first + layout.rowsPerPage, static_cast<int>(candidates_.size()));
    for (int i = first; i < end; i++) {
      const Candidate& c = candidates_[i];
      const int top = layout.rowsTop + (i - first) * (LOG_ROW_HEIGHT + ui::ROW_GAP);
      drawRectOutline(frame, MARGIN, top, INNER_WIDTH, LOG_ROW_HEIGHT, ui::HAIRLINE);
      const Font font = textWidth(Font::Size20, c.name.c_str()) <= playedLeft - MARGIN - 2 * ROW_INSET ? Font::Size20 : Font::Size14;
      ui::drawTextLeft(frame, font, MARGIN + ROW_INSET, top, LOG_ROW_HEIGHT, c.name.c_str());
      drawBox(frame, playedLeft + (PLAYED_COLUMN - BOX) / 2, top + (LOG_ROW_HEIGHT - BOX) / 2, c.playing);
      drawBox(frame, wonLeft + (WON_COLUMN - BOX) / 2, top + (LOG_ROW_HEIGHT - BOX) / 2, c.won);
    }

    char status[64];
    const char* text = logMessage_;
    if (text == nullptr) {
      int won = 0;
      for (const Candidate& c : candidates_) won += c.won ? 1 : 0;
      const int playing = playingCount();
      std::snprintf(status, sizeof(status), "%d %s, %d WON", playing, playing == 1 ? "PLAYER" : "PLAYERS", won);
      text = status;
    }
    drawTextInBox(frame, Font::Size14, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, text);
    if (candidates_.size() >= MAX_CANDIDATES) {
      ui::drawDimmedPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "+ PLAYER");
    } else {
      ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "+ PLAYER", false);
    }
    if (canSave()) {
      ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "SAVE", true);
    } else {
      ui::drawDimmedPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "SAVE");
    }
  }

  // An on/off box: an outline, filled inside when on, as on the filter screen.
  static void drawBox(uint8_t* frame, int left, int top, bool on) {
    drawRectOutline(frame, left, top, BOX, BOX, ui::RULE);
    if (on) fillRect(frame, left + 7, top + 7, BOX - 14, BOX - 14, true);
  }

  // --- The upload screen and the BGG login ---

  // The login is a POST of the password to BGG, which answers with two cookies that last 30 days.
  // Only those are kept, scrambled on the card; the password is wiped once it's in the request.
  enum class Login {
    None,     // nothing tried since the app opened
    Joining,  // on the Wi-Fi screen, with the request ready
    Sending,
    LoggedIn,
    LoggedOut,
    Refused,    // BGG answered, but with no login
    NoCookies,  // a 2xx without the two cookies
    SaveFailed,
    Failed,
    NoWifi,
    NoClock,
    ConfigProblem,
  };

  bool syncRunning() const {
    return sync_ == Sync::Joining || sync_ == Sync::Waiting || sync_ == Sync::Downloading || sync_ == Sync::Stopping;
  }
  bool loginRunning() const { return login_ == Login::Joining || login_ == Login::Sending; }
  bool uploadRunning() const {
    return upload_ == Upload::Joining || upload_ == Upload::Sending || upload_ == Upload::Waiting;
  }
  // The download task does one request at a time, so SYNC, LOG IN and UPLOAD wait for each other.
  bool netRunning() const { return syncRunning() || loginRunning() || uploadRunning(); }

  // The chip's MAC address, as the Wi-Fi passwords are scrambled with.
  static void scrambleKey(uint8_t key[bgg::kScrambleKeyBytes]) { esp_efuse_mac_get_default(key); }

  // UPLOAD on a game's details. Reads the login from the card each time, keeping only whose it is.
  TapResult openUpload() {
    loadSession();
    if (!loginRunning()) login_ = Login::None;
    if (!uploadRunning()) upload_ = Upload::None;
    showUpload_ = false;
    logOutArmed_ = false;
    view_ = View::Upload;
    return TapResult::RedrawFull;
  }

  void loadSession() {
    loggedInAs_.clear();
    if (!storage::ready()) return;
    size_t size = 0;
    const storage::Blob blob = storage::loadBlob(bgg::kSessionSave, size);
    if (!blob) return;
    uint8_t key[bgg::kScrambleKeyBytes];
    scrambleKey(key);
    std::string cookie;
    if (bgg::unpackSession(blob.get(), size, key, cookie)) {
      bgg::sessionUsername(cookie, loggedInAs_);
    } else {
      Serial.println("PocketBGG: ignoring the saved login, which couldn't be read");
    }
    bgg::wipe(cookie);
  }

  // LOG OUT asks first: the first tap turns it into LOG OUT?, and only a second tap there logs
  // out, as a login lost by mistake needs the password typed again. Any other tap takes the
  // question back, and is redrawn even if it does nothing else.
  TapResult tapUpload(int x, int y) {
    const bool armed = logOutArmed_;
    logOutArmed_ = false;
    const TapResult result = tapUploadScreen(x, y, armed);
    return armed && !logOutArmed_ && result == TapResult::Nothing ? TapResult::Redraw : result;
  }

  TapResult tapUploadScreen(int x, int y, bool logOutArmed) {
    if (ui::isOnBack(x, y)) {
      view_ = selected_ >= 0 ? View::Details : View::List;
      if (view_ == View::List && needsRefresh_) applyFilter();
      return TapResult::RedrawFull;
    }
    if (ui::isInBox(x, y, VIEW_LEFT, viewPillTop(), VIEW_WIDTH, ui::PILL_HEIGHT)) return openQueue();
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return startUpload();
    if (!ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return TapResult::Nothing;
    if (netRunning()) return TapResult::Nothing;
    showUpload_ = false;
    if (!loggedInAs_.empty()) {
      if (logOutArmed) return logOut();
      logOutArmed_ = true;
      return TapResult::Redraw;
    }

    // The username comes from config.txt, as for a sync. The token isn't needed, so it goes at once.
    configError_ = readConfig();
    bgg::wipe(config_.token);
    if (configError_ != bgg::ConfigError::None) {
      login_ = Login::ConfigProblem;
      return TapResult::Redraw;
    }
    loginUser_ = config_.username;
    keyboard::Options options;
    options.minLength = 1;
    options.action = "LOG IN";
    options.hint = nullptr;
    keyboard::begin("BGG PASSWORD", options);
    view_ = View::Password;
    return TapResult::RedrawFull;
  }

  // LOG OUT forgets the login on this device. BGG keeps it until it ends by itself; changing
  // the password on bgg.com ends it at once.
  TapResult logOut() {
    if (storage::ready()) storage::eraseBlob(bgg::kSessionSave);
    Serial.println("PocketBGG: logged out");
    loggedInAs_.clear();
    login_ = Login::LoggedOut;
    return TapResult::Redraw;
  }

  TapResult tapPassword(int x, int y) {
    switch (keyboard::onTap(x, y)) {
      case keyboard::Event::None:
        return TapResult::Nothing;
      case keyboard::Event::Changed:
        return TapResult::Redraw;
      case keyboard::Event::Back:
        keyboard::wipe();
        view_ = View::Upload;
        return TapResult::RedrawFull;
      case keyboard::Event::Join:
        break;
    }
    // The password goes straight into the request's body, and the keyboard's copy is wiped.
    std::string password = keyboard::text();
    keyboard::wipe();
    loginBody_ = bgg::loginBody(loginUser_, password);
    bgg::wipe(password);
    view_ = View::Upload;
    if (network::state() == network::State::Connected) {
      sendLogin();
      return TapResult::RedrawFull;
    }
    login_ = Login::Joining;
    return TapResult::OpenWifi;
  }

  void sendLogin() {
    // As for a sync: the certificate needs the date, and the password mustn't go unchecked.
    if (!wallClock::isSet()) {
      endLogin(Login::NoClock);
      return;
    }
    answer_.clear();
    received_ = 0;
    status_ = 0;
    setCookies_.assign(SET_COOKIE_BYTES, '\0');
    download::Options options;
    options.rootCa = bgg::kBggRootCa;
    options.postBody = loginBody_.data();
    options.postBodySize = loginBody_.size();
    options.contentType = bgg::kJsonType;
    options.setCookies = setCookies_.data();
    options.setCookiesBytes = setCookies_.size();
    login_ = Login::Sending;
    Serial.printf("PocketBGG: logging in as %s\n", loginUser_.c_str());
    if (!download::start(bgg::kLoginUrl, download::Sink{this, keepAnswer, dropAnswer}, options)) endLogin(Login::Failed);
  }

  // Once the request has ended: the cookies, scrambled, to the card.
  bool checkLogin() {
    if (download::state() == download::State::Running) return false;
    status_ = download::httpStatus();
    std::string cookie;
    Login result = Login::Failed;
    if (status_ >= 200 && status_ < 300) {
      result = Login::NoCookies;
      if (bgg::sessionCookie(setCookies_.data(), cookie)) result = saveSession(cookie) ? Login::LoggedIn : Login::SaveFailed;
    } else if (status_ >= 400 && status_ < 500) {
      result = Login::Refused;
    }
    bgg::wipe(cookie);
    // Only the status: the answer and its cookies are never logged.
    Serial.printf("PocketBGG: login HTTP %d, %s\n", status_, result == Login::LoggedIn ? "logged in" : "no login");
    endLogin(result);
    return true;
  }

  bool saveSession(const std::string& cookie) {
    uint8_t key[bgg::kScrambleKeyBytes];
    scrambleKey(key);
    std::vector<uint8_t> bytes;
    const bool saved = storage::ready() && bgg::packSession(cookie, key, bytes) &&
                       storage::saveBlob(bgg::kSessionSave, bytes.data(), bytes.size());
    std::fill(bytes.begin(), bytes.end(), 0);
    if (saved) bgg::sessionUsername(cookie, loggedInAs_);
    return saved;
  }

  // The radio goes off, and the request's copies of the password and cookies are wiped.
  void endLogin(Login result) {
    network::turnOff();
    bgg::wipe(loginBody_);
    std::fill(setCookies_.begin(), setCookies_.end(), '\0');
    std::vector<char>().swap(setCookies_);
    std::string().swap(answer_);
    login_ = result;
  }

  const char* loginText(char* out, size_t size) const {
    switch (login_) {
      case Login::None:
        return "";
      case Login::Joining:
        return "JOINING WI-FI";
      case Login::Sending:
        return "LOGGING IN";
      case Login::LoggedIn:
        return "LOGGED IN";
      case Login::LoggedOut:
        return "LOGGED OUT";
      case Login::Refused:
        std::snprintf(out, size, "BGG REFUSED THE LOGIN (HTTP %d)", status_);
        return out;
      case Login::NoCookies:
        return "BGG GAVE NO LOGIN BACK";
      case Login::SaveFailed:
        return "LOGIN COULDN'T BE SAVED ON THE CARD";
      case Login::Failed:
        if (status_ == 0) return "COULDN'T REACH BGG";
        std::snprintf(out, size, "LOGIN FAILED (HTTP %d)", status_);
        return out;
      case Login::NoWifi:
        return "NO WI-FI";
      case Login::NoClock:
        return "CLOCK NOT SET: PASSWORD NOT SENT";
      case Login::ConfigProblem:
        return bgg::configErrorText(configError_);
    }
    return "";
  }

  // --- Uploading the queue ---
  //
  // Each play is its own POST, with the saved login as cookies and no password. A play leaves
  // the queue, and the card, only once BGG's answer gives its new play id. A POST is never
  // retried by itself: if the connection drops after BGG got it, sending it again would log the
  // play twice, so the player decides.
  enum class Upload {
    None,
    Joining,
    Sending,
    Waiting,  // the pause before the next play
    Done,
    NeedLogin,   // UPLOAD tapped with no login
    BadLogin,    // the login on the card couldn't be read
    Rejected,    // BGG answered, but didn't save the play
    Failed,
    Stopped,     // BACK between plays
    NoWifi,
    NoClock,
  };

  TapResult startUpload() {
    if (netRunning() || queue_.empty()) return TapResult::Nothing;
    showUpload_ = true;
    if (loggedInAs_.empty()) {
      upload_ = Upload::NeedLogin;
      return TapResult::Redraw;
    }
    if (!loadCookie()) {
      loggedInAs_.clear();
      upload_ = Upload::BadLogin;
      return TapResult::Redraw;
    }
    uploaded_ = 0;
    uploadTotal_ = static_cast<int>(queue_.size());
    if (network::state() == network::State::Connected) {
      sendPlay();
      return TapResult::Redraw;
    }
    upload_ = Upload::Joining;
    return TapResult::OpenWifi;
  }

  // The login from the card, unscrambled, into cookie_ until the upload ends.
  bool loadCookie() {
    if (!storage::ready()) return false;
    size_t size = 0;
    const storage::Blob blob = storage::loadBlob(bgg::kSessionSave, size);
    if (!blob) return false;
    uint8_t key[bgg::kScrambleKeyBytes];
    scrambleKey(key);
    return bgg::unpackSession(blob.get(), size, key, cookie_);
  }

  // The play at the front of the queue.
  void sendPlay() {
    if (!wallClock::isSet()) {
      endUpload(Upload::NoClock);
      return;
    }
    if (queue_.empty()) {
      endUpload(Upload::Done);
      return;
    }
    playBody_ = bgg::playBody(queue_.front());
    answer_.clear();
    received_ = 0;
    status_ = 0;
    download::Options options;
    options.rootCa = bgg::kBggRootCa;
    options.postBody = playBody_.data();
    options.postBodySize = playBody_.size();
    options.contentType = bgg::kJsonType;
    options.cookie = cookie_.c_str();
    upload_ = Upload::Sending;
    if (!download::start(bgg::kPlayUrl, download::Sink{this, keepAnswer, dropAnswer}, options)) endUpload(Upload::Failed);
  }

  bool checkUpload() {
    if (download::state() == download::State::Running) return false;
    status_ = download::httpStatus();
    uint32_t playId = 0;
    const bgg::PlayLog& play = queue_.front();
    if (status_ == 200 && bgg::parsePlayAnswer(answer_.data(), answer_.size(), playId)) {
      Serial.printf("PocketBGG: play of game %u on %04d-%02d-%02d uploaded, play id %u\n", static_cast<unsigned>(play.gameId),
                    play.year, play.month, play.day, static_cast<unsigned>(playId));
      queue_.erase(queue_.begin());
      saveQueue();
      queueSelected_ = -1;  // the rows moved up, so a choice made before would now be another play
      uploaded_++;
      if (queue_.empty()) {
        endUpload(Upload::Done);
      } else {
        upload_ = Upload::Waiting;
        waitStartMs_ = millis();
      }
      return true;
    }
    // The start of what came back, to see why. It's BGG's page, never the cookies.
    Serial.printf("PocketBGG: play of game %u not uploaded, HTTP %d: %.120s\n", static_cast<unsigned>(play.gameId), status_,
                  answer_.c_str());
    endUpload(status_ == 0 || status_ >= 500 ? Upload::Failed : Upload::Rejected);
    return true;
  }

  void endUpload(Upload result) {
    network::turnOff();
    bgg::wipe(cookie_);
    std::string().swap(playBody_);
    std::string().swap(answer_);
    upload_ = result;
  }

  const char* uploadText(char* out, size_t size) const {
    switch (upload_) {
      case Upload::None:
        return "";
      case Upload::Joining:
        return "JOINING WI-FI";
      case Upload::Sending:
      case Upload::Waiting:
        std::snprintf(out, size, "UPLOADING %d OF %d", uploaded_ + 1, uploadTotal_);
        return out;
      case Upload::Done:
        std::snprintf(out, size, "UPLOADED %d %s", uploaded_, uploaded_ == 1 ? "PLAY" : "PLAYS");
        return out;
      case Upload::NeedLogin:
        return "LOG IN FIRST";
      case Upload::BadLogin:
        return "SAVED LOGIN UNREADABLE: LOG IN";
      case Upload::Rejected:
        std::snprintf(out, size, "NOT SAVED (HTTP %d): LOG IN AGAIN", status_);
        return out;
      case Upload::Failed:
        if (status_ == 0) return "NO ANSWER: CHECK BGG, THEN RETRY";
        std::snprintf(out, size, "UPLOAD FAILED (HTTP %d)", status_);
        return out;
      case Upload::Stopped:
        std::snprintf(out, size, "STOPPED AFTER %d", uploaded_);
        return out;
      case Upload::NoWifi:
        return "NO WI-FI";
      case Upload::NoClock:
        return "CLOCK NOT SET: NOTHING SENT";
    }
    return "";
  }

  void drawUpload(uint8_t* frame) const {
    ui::drawTextLeft(frame, Font::Size14, MARGIN, CAPTION_TOP, CAPTION_HEIGHT, "UPLOAD PLAYS");

    char text[160];
    waitingText(text, sizeof(text));
    drawWrapped(frame, Font::Size30, MARGIN, LIST_TOP + GAP, INNER_WIDTH, text, Align::Center);
    int top = viewPillTop();
    if (queue_.empty()) {
      ui::drawDimmedPill(frame, VIEW_LEFT, top, VIEW_WIDTH, "VIEW");
    } else {
      ui::drawPill(frame, VIEW_LEFT, top, VIEW_WIDTH, "VIEW", false);
    }
    top += ui::PILL_HEIGHT + 2 * GAP;
    fillRect(frame, MARGIN, top, INNER_WIDTH, ui::HAIRLINE, true);
    top += 2 * GAP;

    ui::drawTextLeft(frame, Font::Size14, MARGIN, top, CAPTION_HEIGHT, "BGG LOGIN");
    top += CAPTION_HEIGHT + 4;
    if (loggedInAs_.empty()) {
      std::snprintf(text, sizeof(text), "NOT LOGGED IN");
    } else {
      std::snprintf(text, sizeof(text), "LOGGED IN AS %s", loggedInAs_.c_str());
    }
    top += drawWrapped(frame, Font::Size20, MARGIN, top, INNER_WIDTH, text) + GAP;

    const char* note = loggedInAs_.empty()
                           ? "UPLOADING NEEDS YOUR BGG PASSWORD, TYPED ONCE. IT GOES ONLY TO BGG AND ISN'T KEPT. BGG "
                             "SENDS BACK A LOGIN THAT LASTS 30 DAYS, WHICH IS KEPT SCRAMBLED ON THE CARD."
                           : "THE LOGIN IS KEPT SCRAMBLED ON THE CARD UNTIL BGG ENDS IT, AFTER 30 DAYS. LOG OUT FORGETS "
                             "IT HERE; CHANGING YOUR PASSWORD ON BGG ENDS IT EVERYWHERE.";
    top += drawWrapped(frame, Font::Size14, MARGIN, top, INNER_WIDTH, note) + GAP;
    // A login for one account and a list synced from another would upload to the wrong one.
    if (!loggedInAs_.empty() && !username_.empty() && strcasecmp(loggedInAs_.c_str(), username_.c_str()) != 0) {
      std::snprintf(text, sizeof(text), "THIS LOGIN IS FOR %s, BUT THE LIST WAS SYNCED FOR %s.", loggedInAs_.c_str(),
                    username_.c_str());
      drawWrapped(frame, Font::Size14, MARGIN, top, INNER_WIDTH, text);
    }

    char status[64];
    const char* shown = logOutArmed_ ? "TAP AGAIN TO LOG OUT"
                        : showUpload_ ? uploadText(status, sizeof(status))
                                      : loginText(status, sizeof(status));
    const Font statusFont = textWidth(Font::Size14, shown) <= INNER_WIDTH ? Font::Size14 : Font::Size10;
    drawTextInBox(frame, statusFont, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, shown);

    // LOG IN, the first thing to do, is the strong button until there's a login; then UPLOAD.
    // Asking LOG OUT? fills the pill, so the second tap is plainly a different thing.
    const char* account = loginRunning() ? "LOGGING IN" : loggedInAs_.empty() ? "LOG IN" : logOutArmed_ ? "LOG OUT?" : "LOG OUT";
    if (netRunning()) {
      ui::drawDimmedPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, account);
    } else {
      ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, account, loggedInAs_.empty() || logOutArmed_);
    }
    const int uploadLeft = MARGIN + HALF_WIDTH + GAP;
    if (uploadRunning()) {
      ui::drawDimmedPill(frame, uploadLeft, BUTTON_TOP, HALF_WIDTH, "UPLOADING");
    } else if (netRunning() || queue_.empty() || loggedInAs_.empty()) {
      ui::drawDimmedPill(frame, uploadLeft, BUTTON_TOP, HALF_WIDTH, "UPLOAD");
    } else {
      ui::drawPill(frame, uploadLeft, BUTTON_TOP, HALF_WIDTH, "UPLOAD", true);
    }
  }

  // The upload screen's headline, "3 PLAYS WAITING", and the VIEW pill under it. Drawing and
  // tapping both ask viewPillTop(), so they can't drift apart.
  void waitingText(char* out, size_t size) const {
    if (queue_.empty()) {
      std::snprintf(out, size, "NO PLAYS WAITING");
    } else {
      std::snprintf(out, size, "%u %s WAITING", static_cast<unsigned>(queue_.size()), queue_.size() == 1 ? "PLAY" : "PLAYS");
    }
  }
  int viewPillTop() const {
    char text[48];
    waitingText(text, sizeof(text));
    return LIST_TOP + GAP + wrappedHeight(Font::Size30, INNER_WIDTH, text) + GAP;
  }

  // --- The plays waiting ---

  // VIEW: every waiting play, oldest first as they upload, a row each with the game and a line
  // of the date and who played. Tap one to choose it, then EDIT or DELETE.
  TapResult openQueue() {
    if (queue_.empty()) return TapResult::Nothing;
    queuePage_ = 0;
    queueSelected_ = -1;
    deleteArmed_ = false;
    view_ = View::Queue;
    return TapResult::RedrawFull;
  }

  // The game's name from the collection, or its BGG id if a sync has taken it out since.
  std::string queuedGameName(uint32_t gameId) const {
    for (const bgg::Game& g : games_) {
      if (g.id == gameId) return g.name;
    }
    char text[32];
    std::snprintf(text, sizeof(text), "BGG GAME %u", static_cast<unsigned>(gameId));
    return text;
  }

  // Each row's height and the first row of each page, measured afresh: an upload takes plays out
  // while the list is open, and 50 rows measure in no time.
  struct QueueLayout {
    std::vector<int> heights;
    std::vector<int> pages;
  };
  QueueLayout queueLayout() const {
    QueueLayout layout;
    for (const bgg::PlayLog& play : queue_) {
      const std::string name = queuedGameName(play.gameId);
      const std::string summary = bgg::playSummary(play);
      layout.heights.push_back(ROW_PAD_TOP + wrappedHeight(NAME_FONT, NAME_WIDTH, name.c_str()) +
                               wrappedHeight(META_FONT, NAME_WIDTH, summary.c_str()) + ROW_PAD_BOTTOM);
    }
    layout.pages = bgg::paginate(layout.heights, LIST_ROOM, ui::ROW_GAP);
    return layout;
  }
  int queuePageEnd(const QueueLayout& layout, int page) const {
    return page + 1 < static_cast<int>(layout.pages.size()) ? layout.pages[page + 1] : static_cast<int>(queue_.size());
  }
  // The page shown, kept in range as plays leave.
  int shownQueuePage(const QueueLayout& layout) const {
    return std::min(queuePage_, static_cast<int>(layout.pages.size()) - 1);
  }
  bool canChangeQueue() const { return !uploadRunning() && queueSelected_ >= 0 && queueSelected_ < static_cast<int>(queue_.size()); }

  // DELETE asks first, as LOG OUT does: DELETE? until the next tap, which deletes only if it's
  // there again.
  TapResult tapQueue(int x, int y) {
    const bool armed = deleteArmed_;
    deleteArmed_ = false;
    const TapResult result = tapQueueScreen(x, y, armed);
    return armed && !deleteArmed_ && result == TapResult::Nothing ? TapResult::Redraw : result;
  }

  TapResult tapQueueScreen(int x, int y, bool deleteArmed) {
    if (ui::isOnBack(x, y)) {
      view_ = View::Upload;
      return TapResult::RedrawFull;
    }
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
      if (!canChangeQueue()) return TapResult::Nothing;
      return openEdit(queueSelected_);
    }
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
      if (!canChangeQueue()) return TapResult::Nothing;
      if (!deleteArmed) {
        deleteArmed_ = true;
        return TapResult::Redraw;
      }
      const bgg::PlayLog gone = queue_[queueSelected_];
      if (!bgg::removeQueued(queue_, static_cast<size_t>(queueSelected_))) return TapResult::Nothing;
      saveQueue();
      Serial.printf("PocketBGG: waiting play %d deleted (game %u on %04d-%02d-%02d)\n", queueSelected_ + 1,
                    static_cast<unsigned>(gone.gameId), gone.year, gone.month, gone.day);
      queueSelected_ = -1;
      return TapResult::Redraw;
    }
    const QueueLayout layout = queueLayout();
    if (queue_.empty()) return TapResult::Nothing;
    const int page = shownQueuePage(layout);
    int top = LIST_TOP;
    for (int row = layout.pages[page]; row < queuePageEnd(layout, page); row++) {
      if (ui::isInBox(x, y, MARGIN, top, INNER_WIDTH, layout.heights[row])) {
        if (row == queueSelected_) return TapResult::Nothing;
        queueSelected_ = row;
        return TapResult::Redraw;
      }
      top += layout.heights[row] + ui::ROW_GAP;
    }
    return TapResult::Nothing;
  }

  // EDIT: the LOG PLAY screen, filled in with the play. SAVE puts it back in its place.
  TapResult openEdit(int index) {
    const bgg::PlayLog& play = queue_[index];
    editing_ = index;
    logGameId_ = play.gameId;
    logGameName_ = queuedGameName(play.gameId);
    setToday();
    logYear_ = play.year;
    logMonth_ = play.month;
    logDay_ = play.day;
    candidates_.clear();
    for (const bgg::EditCandidate& c : bgg::editCandidates(loadRegulars(), play)) {
      candidates_.push_back(Candidate{c.name, c.username, c.playing, c.won});
    }
    logPage_ = 0;
    logMessage_ = nullptr;
    view_ = View::LogPlay;
    return TapResult::RedrawFull;
  }

  void drawQueue(uint8_t* frame) const {
    const QueueLayout layout = queueLayout();
    ui::drawTextLeft(frame, Font::Size14, MARGIN, CAPTION_TOP, CAPTION_HEIGHT, "PLAYS WAITING");
    if (queue_.empty()) {
      const char* text = "NO PLAYS WAITING.";
      const int height = wrappedHeight(Font::Size20, INNER_WIDTH, text);
      drawWrapped(frame, Font::Size20, MARGIN, LIST_TOP + (LIST_ROOM - height) / 2, INNER_WIDTH, text, Align::Center);
    } else {
      const int page = shownQueuePage(layout);
      char caption[24];
      std::snprintf(caption, sizeof(caption), "PAGE %d OF %u", page + 1, static_cast<unsigned>(layout.pages.size()));
      const int width = textWidth(Font::Size14, caption);
      ui::drawTextLeft(frame, Font::Size14, MARGIN + INNER_WIDTH - width, CAPTION_TOP, CAPTION_HEIGHT, caption);
      int top = LIST_TOP;
      for (int row = layout.pages[page]; row < queuePageEnd(layout, page); row++) {
        const bgg::PlayLog& play = queue_[row];
        // The chosen play is framed, never filled: the selection changes with every tap.
        drawRectOutline(frame, MARGIN, top, INNER_WIDTH, layout.heights[row], row == queueSelected_ ? ui::FRAME : ui::HAIRLINE);
        const std::string name = queuedGameName(play.gameId);
        const std::string summary = bgg::playSummary(play);
        const int nameHeight = drawWrapped(frame, NAME_FONT, MARGIN + ROW_INSET, top + ROW_PAD_TOP, NAME_WIDTH, name.c_str());
        drawWrapped(frame, META_FONT, MARGIN + ROW_INSET, top + ROW_PAD_TOP + nameHeight, NAME_WIDTH, summary.c_str());
        top += layout.heights[row] + ui::ROW_GAP;
      }
    }

    const char* status = deleteArmed_                ? "TAP AGAIN TO DELETE"
                         : uploadRunning()           ? "UPLOADING: PLAYS CAN'T CHANGE NOW"
                         : queue_.empty()            ? ""
                         : queueSelected_ < 0        ? "TAP A PLAY TO CHOOSE IT"
                                                     : "* MARKS WHO WON";
    drawTextInBox(frame, Font::Size14, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, status);
    const int deleteLeft = MARGIN + HALF_WIDTH + GAP;
    if (canChangeQueue()) {
      ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "EDIT", false);
      ui::drawPill(frame, deleteLeft, BUTTON_TOP, HALF_WIDTH, deleteArmed_ ? "DELETE?" : "DELETE", deleteArmed_);
    } else {
      ui::drawDimmedPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "EDIT");
      ui::drawDimmedPill(frame, deleteLeft, BUTTON_TOP, HALF_WIDTH, "DELETE");
    }
  }

  // --- The filter screen ---

  TapResult tapFilters(int x, int y) {
    if (ui::isOnBack(x, y)) {
      applyFilter();
      return TapResult::RedrawFull;
    }
    for (int row = 0; row < FILTER_ROWS; row++) {
      if (!ui::isInBox(x, y, MARGIN, filterRowTop(row), INNER_WIDTH, FILTER_ROW_HEIGHT)) continue;
      if (row == PLAYED_ROW) {
        filter_.playedOnly = !filter_.playedOnly;
      } else if (row == PLAYERS_ROW) {
        filter_.players = bgg::nextPlayers(filter_.players);
      } else if (row == ORDER_ROW) {
        filter_.order = filter_.order == bgg::Order::Name ? bgg::Order::LastPlayed : bgg::Order::Name;
      } else if (!bgg::toggleStatus(filter_, bgg::kStatusNames[row].flag)) {
        return TapResult::Nothing;  // the last status chosen stays on
      }
      saveFilter();
      return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  void drawFilters(uint8_t* frame) const {
    // How many games these choices show, so a change can be judged before leaving.
    char caption[40];
    const size_t shown = bgg::visibleGames(games_, filter_).size();
    std::snprintf(caption, sizeof(caption), "SHOWING %u OF %u", static_cast<unsigned>(shown), static_cast<unsigned>(games_.size()));
    ui::drawTextLeft(frame, Font::Size14, MARGIN, CAPTION_TOP, CAPTION_HEIGHT, caption);

    char count[16];
    for (int row = 0; row < bgg::kStatusCount; row++) {
      const bgg::StatusName& status = bgg::kStatusNames[row];
      std::snprintf(count, sizeof(count), "%d", bgg::countWithStatus(games_, status.flag));
      drawFilterRow(frame, row, status.label, count, (filter_.statuses & status.flag) != 0);
    }
    drawFilterRow(frame, PLAYED_ROW, "PLAYED AT LEAST ONCE", "", filter_.playedOnly);

    char players[8];
    bgg::playersLabel(filter_.players, players, sizeof(players));
    drawChoiceRow(frame, PLAYERS_ROW, "PLAYERS", players);
    drawChoiceRow(frame, ORDER_ROW, "ORDER", bgg::orderLabel(filter_.order));
  }

  // A label on the left and the choice a tap steps on the right.
  static void drawChoiceRow(uint8_t* frame, int row, const char* label, const char* choice) {
    const int top = filterRowTop(row);
    drawRectOutline(frame, MARGIN, top, INNER_WIDTH, FILTER_ROW_HEIGHT, ui::HAIRLINE);
    ui::drawTextLeft(frame, Font::Size20, MARGIN + ROW_INSET, top, FILTER_ROW_HEIGHT, label);
    const int width = textWidth(Font::Size20, choice);
    ui::drawTextLeft(frame, Font::Size20, MARGIN + INNER_WIDTH - ROW_INSET - width, top, FILTER_ROW_HEIGHT, choice);
  }

  // A label, a count beside the box, and the box: an outline when off, filled inside when on.
  static void drawFilterRow(uint8_t* frame, int row, const char* label, const char* count, bool on) {
    const int top = filterRowTop(row);
    drawRectOutline(frame, MARGIN, top, INNER_WIDTH, FILTER_ROW_HEIGHT, ui::HAIRLINE);
    ui::drawTextLeft(frame, Font::Size20, MARGIN + ROW_INSET, top, FILTER_ROW_HEIGHT, label);
    const int boxLeft = MARGIN + INNER_WIDTH - ROW_INSET - BOX;
    const int boxTop = top + (FILTER_ROW_HEIGHT - BOX) / 2;
    if (count[0] != '\0') {
      const int width = textWidth(Font::Size14, count);
      ui::drawTextLeft(frame, Font::Size14, boxLeft - GAP - width, top, FILTER_ROW_HEIGHT, count);
    }
    drawRectOutline(frame, boxLeft, boxTop, BOX, BOX, ui::RULE);
    if (on) fillRect(frame, boxLeft + 7, boxTop + 7, BOX - 14, BOX - 14, true);
  }

  void loadFilter() {
    if (!storage::ready()) return;
    uint8_t data[bgg::kFilterBytes];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(bgg::kFilterSave, version, data, sizeof(data), size) && !bgg::unpackFilter(version, data, size, filter_)) {
      Serial.println("PocketBGG: ignoring the saved filter");
    }
  }

  // On every change, as the save rules ask.
  void saveFilter() {
    if (!storage::ready()) {
      filterSaveFailed_ = false;
      return;
    }
    uint8_t data[bgg::kFilterBytes];
    const size_t size = bgg::packFilter(filter_, data);
    filterSaveFailed_ = !storage::save(bgg::kFilterSave, bgg::kFilterVersion, data, size);
  }

  // The rows stack from the top of the list, so a row's top is the sum of the ones above it on
  // its page. Drawing and tapping both ask this, so they can't drift apart.
  int rowTop(int row) const {
    int top = LIST_TOP;
    for (int r = firstRow(); r < row; r++) top += heights_[r] + ui::ROW_GAP;
    return top;
  }

  enum class Sync {
    Never,
    ConfigProblem,
    Joining,
    Downloading,
    Waiting,  // BGG answered 202, so a wait before asking again
    Stopping,
    Synced,
    PlaysStopped,  // the collection synced, but not every page of plays
    CoversStopped,  // the collection and plays synced, but not every cover
    StillQueued,  // still 202 after every attempt
    BgError,      // BGG answered with an error, such as an unknown username
    BadAnswer,    // an answer the parser couldn't read, such as one cut off
    TokenRefused,
    Failed,
    NoWifi,
    NoClock,
  };

  // SYNC: the config first, so a missing or broken file never turns the radio on. Then straight
  // to work if Wi-Fi is already up, otherwise the Wi-Fi screen first.
  TapResult startSync() {
    if (netRunning()) return TapResult::Nothing;
    configError_ = readConfig();
    if (configError_ != bgg::ConfigError::None) {
      sync_ = Sync::ConfigProblem;
      return TapResult::Redraw;
    }
    if (network::state() == network::State::Connected) {
      startWork();
      return TapResult::Redraw;
    }
    sync_ = Sync::Joining;
    return TapResult::OpenWifi;
  }

  // Read on each SYNC rather than at boot, so a corrected file counts at once, and the token is
  // in memory only while it's needed.
  bgg::ConfigError readConfig() {
    size_t size = 0;
    storage::Blob file = storage::readFile(bgg::kConfigPath, bgg::kMaxConfigBytes, size);
    if (!file) {
      // readFile() says nothing for a missing file and one too big, so look for it.
      for (const std::string& name : storage::listFolder(bgg::kConfigFolder, 64)) {
        if (strcasecmp(name.c_str(), bgg::kConfigFile) == 0) return bgg::ConfigError::Unreadable;
      }
      return bgg::ConfigError::Missing;
    }
    const bgg::ConfigError error = bgg::parseConfig(reinterpret_cast<const char*>(file.get()), size, config_);
    std::memset(file.get(), 0, size);  // the file's copy of the token, before the memory is freed
    if (error == bgg::ConfigError::None) {
      // The token's length helps spot a bad paste; the token itself is never logged.
      Serial.printf("PocketBGG config: username %s, token found (%u characters)\n", config_.username.c_str(),
                    static_cast<unsigned>(config_.token.size()));
    } else {
      Serial.printf("PocketBGG config: %s\n", bgg::configErrorText(error));
    }
    return error;
  }

  void startWork() {
    // A certificate is valid between two dates, so checking one needs the real date. Without
    // it every certificate would look expired or not yet valid, and the token mustn't be sent
    // unchecked.
    if (!wallClock::isSet()) {
      finishSync(Sync::NoClock);
      return;
    }
    username_ = config_.username;
    coversFailed_ = 0;
    url_ = std::string(COLLECTION_URL) + bgg::urlEncode(username_);
    authorization_ = "Bearer " + config_.token;
    bgg::wipe(config_.token);  // now only in the header, which every request reuses
    phase_ = Phase::Collection;
    attempt_ = 0;
    startAttempt();
  }

  void startAttempt() {
    attempt_++;
    answer_.clear();
    answer_.reserve(phase_ == Phase::Plays ? EXPECTED_PAGE_BYTES : EXPECTED_ANSWER_BYTES);
    received_ = 0;
    shownBytes_ = 0;
    status_ = 0;

    download::Options options;
    options.rootCa = bgg::kBggRootCa;
    options.headerName = "Authorization";
    options.headerValue = authorization_.c_str();
    sync_ = Sync::Downloading;
    if (!download::start(url_.c_str(), download::Sink{this, keepAnswer, dropAnswer}, options)) finishSync(Sync::Failed);
  }

  // The list as it was last synced, from the card, with no network. A damaged save is ignored,
  // so the app starts empty rather than half-restored.
  void loadList() {
    if (!storage::ready()) return;
    size_t size = 0;
    const storage::Blob blob = storage::loadBlob(bgg::kListSave, size);
    if (!blob) return;
    bgg::SavedList list;
    if (!bgg::unpackList(blob.get(), size, list)) {
      Serial.println("PocketBGG: ignoring the saved list, which couldn't be read");
      return;
    }
    Serial.printf("PocketBGG: %u games from the card, %u bytes\n", static_cast<unsigned>(list.games.size()), static_cast<unsigned>(size));
    syncedAt_ = list.syncedAt;
    synced_ = true;
    showGames(std::move(list.games));
  }

  // Straight after a sync, in loop(): the card shares the panel's bus, so nothing is written from
  // the download task. saveBlob() writes a temp file, reads it back and then replaces the old
  // one, so a power cut leaves the old list or the new, never a broken one.
  void saveList() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    bgg::SavedList list;
    list.syncedAt = syncedAt_;
    list.games = games_;
    std::vector<uint8_t> bytes;
    if (!bgg::packList(list, bytes)) {
      // Something the parser let through that the save can't hold. Kept on screen, not saved.
      Serial.println("PocketBGG: the list couldn't be packed to save");
      saveFailed_ = true;
      return;
    }
    saveFailed_ = !storage::saveBlob(bgg::kListSave, bytes.data(), bytes.size());
    Serial.printf("PocketBGG: saved %u bytes%s\n", static_cast<unsigned>(bytes.size()), saveFailed_ ? ", FAILED" : "");
  }

  // In loop(), once the download has ended: the parse is quick (7 ms for 143 games on a PC), so
  // it runs here rather than in a task of its own.
  void readCollection() {
    bgg::Collection collection;
    const bgg::ParseResult result = bgg::parseCollection(answer_.data(), answer_.size(), collection);
    std::string().swap(answer_);  // give the PSRAM back
    switch (result) {
      case bgg::ParseResult::Ok:
        Serial.printf("PocketBGG: %u games, of %u BGG says it sent\n", static_cast<unsigned>(collection.games.size()),
                      static_cast<unsigned>(collection.totalItems));
        // Until the plays have been read again, each game keeps the date it had.
        bgg::carryLastPlayed(collection.games, games_);
        showGames(std::move(collection.games));
        synced_ = true;
        // The clock is set: the certificate check needed it.
        syncedAt_ = static_cast<uint32_t>(std::time(nullptr));
        saveList();
        startPlays();
        return;
      case bgg::ParseResult::BgError:
        bgError_ = collection.error;
        Serial.printf("PocketBGG: BGG said \"%s\"\n", bgError_.c_str());
        finishSync(Sync::BgError);
        return;
      case bgg::ParseResult::NotCollection:
      case bgg::ParseResult::Incomplete:
        Serial.printf("PocketBGG: the answer couldn't be read (%s)\n", result == bgg::ParseResult::Incomplete ? "cut off" : "not a collection");
        finishSync(Sync::BadAnswer);
        return;
    }
  }

  // --- The plays, for last-played dates ---

  void startPlays() {
    phase_ = Phase::Plays;
    latest_.clear();
    playerCounts_.clear();
    history_.clear();
    history_.setSelf(username_);
    playsPage_ = 1;
    playsPages_ = 0;
    nextPage();
  }

  // The page after a pause, so BGG isn't asked too quickly; the first straight away.
  void nextPage() {
    url_ = std::string(PLAYS_URL) + bgg::urlEncode(username_) + "&page=" + std::to_string(playsPage_);
    attempt_ = 0;
    if (playsPage_ == 1) {
      startAttempt();
    } else {
      sync_ = Sync::Waiting;
      waitingForBgg_ = false;
      waitStartMs_ = millis();
    }
  }

  // In loop(), once a page has come. Pages come newest first, so a game's date is final as soon
  // as it's seen, and it's shown straight away.
  void readPlaysPage() {
    bgg::PlaysPage page;
    const bgg::PlaysResult result = bgg::parsePlaysPage(answer_.data(), answer_.size(), page);
    std::string().swap(answer_);
    if (result != bgg::PlaysResult::Ok) {
      Serial.printf("PocketBGG: plays page %d couldn't be read (%d)\n", playsPage_, static_cast<int>(result));
      finishSync(Sync::PlaysStopped);
      return;
    }
    bgg::addPlays(page, latest_);
    bgg::addPlayers(page, playerCounts_);
    history_.addPage(page);
    playsPages_ = bgg::playsPages(page.total);
    const bool complete = playsPage_ >= playsPages_;
    bgg::applyLastPlayed(games_, latest_, complete);
    Serial.printf("PocketBGG: plays page %d of %d, %u plays\n", playsPage_, playsPages_, static_cast<unsigned>(page.plays.size()));
    if (!complete) {
      playsPage_++;
      nextPage();
      return;
    }
    // latest_ holds every game played, some not in the collection, so count the collection's.
    unsigned dated = 0;
    for (const bgg::Game& g : games_) dated += g.lastPlayed != 0;
    Serial.printf("PocketBGG: last-played dates for %u of %u games\n", dated, static_cast<unsigned>(games_.size()));
    saveList();
    saveRegulars();
    saveHistory();
    refreshOrder();
    startCovers();
  }

  // --- The covers ---

  // The covers saved on the card, from one listing of the save folder: each one's name says
  // which game and which picture it is.
  static std::vector<bgg::SavedThumb> savedCovers() {
    std::vector<bgg::SavedThumb> saved;
    bgg::SavedThumb thumb;
    for (const std::string& file : storage::listFolder(storage::SAVE_FOLDER, 8192)) {
      if (bgg::parseThumbFile(file, thumb)) saved.push_back(thumb);
    }
    return saved;
  }

  // Every game whose cover isn't saved yet, or has changed on BGG. A sync that stopped partway
  // carries on here next time, with only what's still missing.
  void startCovers() {
    phase_ = Phase::Covers;
    bgg::wipe(authorization_);  // the image server needs no token, so it's done with
    covers_.clear();
    const std::vector<bgg::SavedThumb> saved = savedCovers();
    for (const int i : bgg::thumbsToFetch(games_, saved)) {
      covers_.push_back(Cover{games_[i].id, bgg::picId(games_[i].thumbnail), games_[i].thumbnail});
    }
    coverAt_ = 0;
    coversFetched_ = 0;
    coversUnanswered_ = 0;
    coversStartMs_ = millis();
    lastCoverDrawMs_ = millis();
    Serial.printf("PocketBGG: %u covers to fetch, %u saved already\n", static_cast<unsigned>(covers_.size()),
                  static_cast<unsigned>(saved.size()));
    if (covers_.empty()) {
      finishCovers();
    } else {
      startCover();
    }
  }

  void startCover() {
    answer_.clear();
    answer_.reserve(EXPECTED_COVER_BYTES);
    received_ = 0;
    shownBytes_ = 0;
    status_ = 0;
    url_ = covers_[coverAt_].url;
    coverStartMs_ = millis();

    download::Options options;
    options.rootCa = bgg::kAmazonRootCa;
    sync_ = Sync::Downloading;
    if (!download::start(url_.c_str(), download::Sink{this, keepAnswer, dropAnswer}, options)) finishSync(Sync::Failed);
  }

  // In loop(), once a cover has come: decoded, dithered and saved straight away, so a sync
  // stopped later keeps it. One that can't be had is counted and skipped. True asks for a redraw.
  bool readCover() {
    const Cover& cover = covers_[coverAt_];
    status_ = download::httpStatus();
    const unsigned fetchMs = static_cast<unsigned>(millis() - coverStartMs_);
    bool redraw = false;
    if (status_ == 200) {
      coversUnanswered_ = 0;
      const uint32_t decodeStartMs = millis();
      bgg::Picture picture;
      const bgg::PictureResult result = bgg::makePicture(reinterpret_cast<const uint8_t*>(answer_.data()), answer_.size(),
                                                         PICTURE_BOX, PICTURE_BOX, picture);
      const unsigned decodeMs = static_cast<unsigned>(millis() - decodeStartMs);
      std::vector<uint8_t> bytes;
      if (result == bgg::PictureResult::Ok) bgg::packPicture(picture, bytes);
      if (result == bgg::PictureResult::Ok && storage::saveBlob(bgg::thumbName(cover.gameId, cover.pic).c_str(), bytes.data(), bytes.size())) {
        coversFetched_++;
        Serial.printf("PocketBGG: cover %u of %u, game %u, %u bytes in %u ms, decoded in %u ms\n", coverAt_ + 1,
                      static_cast<unsigned>(covers_.size()), static_cast<unsigned>(cover.gameId),
                      static_cast<unsigned>(answer_.size()), fetchMs, decodeMs);
        // The game on screen got its cover: show it now.
        if (view_ == View::Details && games_[visible_[selected_]].id == cover.gameId) {
          picture_ = std::move(picture);
          redraw = true;
        }
      } else {
        coversFailed_++;
        Serial.printf("PocketBGG: cover for game %u: %s\n", static_cast<unsigned>(cover.gameId),
                      result == bgg::PictureResult::Ok ? "couldn't be saved" : bgg::pictureErrorText(result));
      }
    } else {
      coversFailed_++;
      if (status_ == 0) coversUnanswered_++;
      Serial.printf("PocketBGG: cover for game %u: HTTP %d\n", static_cast<unsigned>(cover.gameId), status_);
    }
    std::string().swap(answer_);

    if (coversUnanswered_ >= MAX_COVERS_UNANSWERED) {
      finishSync(Sync::Failed);
      return true;
    }
    coverAt_++;
    if (coverAt_ >= static_cast<int>(covers_.size())) {
      finishCovers();
      return true;
    }
    startCover();
    // The status line shows on the list only, and every few seconds is enough.
    if (view_ == View::List && millis() - lastCoverDrawMs_ >= COVER_PROGRESS_MS) {
      lastCoverDrawMs_ = millis();
      redraw = true;
    }
    return redraw;
  }

  // After every cover has been tried: the saved ones no game shows any more are deleted, the
  // covers of games that left the collection and the old ones of games whose cover changed.
  void finishCovers() {
    unsigned deleted = 0;
    for (const bgg::SavedThumb& old : bgg::staleThumbs(games_, savedCovers())) {
      deleted += storage::eraseBlob(bgg::thumbName(old.gameId, old.pic).c_str()) ? 1 : 0;
    }
    Serial.printf("PocketBGG: covers: %d fetched, %d failed, %u old ones deleted, in %u s\n", coversFetched_, coversFailed_,
                  deleted, static_cast<unsigned>((millis() - coversStartMs_) / 1000));
    finishSync(Sync::Synced);
  }

  // A game's cover from the card, when its details open: a few KB, already dithered.
  void loadCover(const bgg::Game& game) {
    picture_ = bgg::Picture();
    const uint32_t pic = bgg::picId(game.thumbnail);
    if (pic == 0 || !storage::ready()) return;
    size_t size = 0;
    const storage::Blob blob = storage::loadBlob(bgg::thumbName(game.id, pic).c_str(), size);
    if (blob && !bgg::unpackPicture(blob.get(), size, picture_)) {
      Serial.printf("PocketBGG: ignoring game %u's saved cover, which couldn't be read\n", static_cast<unsigned>(game.id));
    }
  }

  // A sort by last played has to be redone once the dates change. The list is redone at once;
  // the details or filter screen redo it on leaving, so neither is pulled away under the player.
  void refreshOrder() {
    if (filter_.order != bgg::Order::LastPlayed) return;
    if (view_ == View::List) {
      applyFilter();
    } else {
      needsRefresh_ = true;
    }
  }

  // The download task hands BGG's answer over here, in memory only: the card and panel share a
  // bus, so nothing goes to the card from that task.
  static bool keepAnswer(void* context, const uint8_t* data, size_t size) {
    PocketBgg& app = *static_cast<PocketBgg*>(context);
    if (app.answer_.size() + size > MAX_ANSWER_BYTES) return false;
    app.answer_.append(reinterpret_cast<const char*>(data), size);
    app.received_ = app.answer_.size();
    return true;
  }
  static void dropAnswer(void* context) {
    PocketBgg& app = *static_cast<PocketBgg*>(context);
    app.answer_.clear();
    app.received_ = 0;
  }

  // Done with the network, so the radio goes off: a running radio drains the battery. And done
  // with the token.
  void finishSync(Sync result) {
    network::turnOff();
    bgg::wipe(authorization_);
    bgg::wipe(config_.token);
    std::string().swap(answer_);
    history_.clear();  // a part read is never saved: the last whole history stays
    // The collection is saved already. The dates read so far are kept and saved, whether every
    // page came or the plays stopped partway, and a failure then says it was the plays.
    if (phase_ == Phase::Plays) {
      saveList();
      refreshOrder();
      if (result != Sync::Synced && result != Sync::Never) result = Sync::PlaysStopped;
    }
    // The dates were saved before the covers began, and each cover as it came.
    if (phase_ == Phase::Covers && result != Sync::Synced && result != Sync::Never) result = Sync::CoversStopped;
    phase_ = Phase::Collection;
    sync_ = result;
  }

  // Leaving while joining or between requests: no download is running, so the radio can go.
  void stopSync() {
    if (sync_ != Sync::Joining && sync_ != Sync::Waiting) return;
    finishSync(Sync::Never);
  }

  // "READING PLAYS, PAGE 12 OF 34", or without the count until the first page says it.
  const char* playsText(char* out, size_t size) const {
    if (playsPages_ == 0) {
      std::snprintf(out, size, "READING PLAYS, PAGE %d", playsPage_);
    } else {
      std::snprintf(out, size, "READING PLAYS, PAGE %d OF %d", playsPage_, playsPages_);
    }
    return out;
  }

  // "SYNCED 20 NOV, 22:53", in the time zone chosen in Settings.
  const char* syncedText(char* out, size_t size) const {
    if (syncedAt_ == 0) return "SYNCED";
    static const char* const MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    const time_t when = static_cast<time_t>(syncedAt_);
    tm local{};
    localtime_r(&when, &local);
    std::snprintf(out, size, "SYNCED %d %s, %02d:%02d", local.tm_mday, MONTHS[local.tm_mon % 12], local.tm_hour, local.tm_min);
    return out;
  }

  const char* statusText(char* out, size_t size) const {
    switch (sync_) {
      case Sync::Never:
        return synced_ ? syncedText(out, size) : "NOT SYNCED YET";
      case Sync::Joining:
        return "JOINING WI-FI";
      case Sync::ConfigProblem:
        return bgg::configErrorText(configError_);
      case Sync::Downloading:
        if (phase_ == Phase::Plays) return playsText(out, size);
        if (phase_ == Phase::Covers) {
          std::snprintf(out, size, "FETCHING COVERS, %d OF %u", coverAt_ + 1, static_cast<unsigned>(covers_.size()));
          return out;
        }
        if (received_.load() == 0) {
          std::snprintf(out, size, attempt_ == 1 ? "ASKING BGG FOR YOUR COLLECTION" : "ASKING AGAIN (%d OF %d)", attempt_, MAX_ATTEMPTS);
        } else {
          std::snprintf(out, size, "DOWNLOADING, %u KB", static_cast<unsigned>(received_.load() / 1024));
        }
        return out;
      case Sync::Waiting:
        if (waitingForBgg_) {
          std::snprintf(out, size, "BGG IS PREPARING IT (%d OF %d)", attempt_, MAX_ATTEMPTS);
          return out;
        }
        return playsText(out, size);
      case Sync::Stopping:
        return "STOPPING";
      case Sync::Synced:
        if (coversFailed_ > 0) {
          std::snprintf(out, size, "SYNCED. %d %s COULDN'T BE FETCHED", coversFailed_, coversFailed_ == 1 ? "COVER" : "COVERS");
          return out;
        }
        return syncedText(out, size);
      case Sync::PlaysStopped:
        if (playsPages_ == 0) return "SYNCED, BUT THE PLAYS COULDN'T BE READ";
        std::snprintf(out, size, "SYNCED. PLAYS STOPPED AT PAGE %d OF %d", playsPage_, playsPages_);
        return out;
      case Sync::CoversStopped:
        std::snprintf(out, size, "SYNCED. COVERS STOPPED AT %d OF %u", coverAt_ + 1, static_cast<unsigned>(covers_.size()));
        return out;
      case Sync::StillQueued:
        return "BGG IS STILL PREPARING IT. TRY AGAIN SOON";
      case Sync::BgError:
        std::snprintf(out, size, "BGG: %s", bgError_.c_str());
        return textWidth(Font::Size10, out) <= INNER_WIDTH ? out : "BGG ANSWERED WITH AN ERROR";
      case Sync::BadAnswer:
        return "BGG'S ANSWER COULDN'T BE READ";
      case Sync::TokenRefused:
        std::snprintf(out, size, "BGG REFUSED THE TOKEN (HTTP %d)", status_);
        return out;
      case Sync::Failed:
        if (status_ == 0) return "NO ANSWER FROM BGG";
        std::snprintf(out, size, "BGG ANSWERED HTTP %d", status_);
        return out;
      case Sync::NoClock:
        return "CLOCK NOT SET: TOKEN NOT SENT";
      case Sync::NoWifi:
        return "NO WI-FI, SO NOT SYNCED";
    }
    return "";
  }

  void drawActions(uint8_t* frame) const {
    char buffer[96];
    const char* status = statusText(buffer, sizeof(buffer));
    // Size14, stepping down a cut for a long username rather than cutting it short.
    const Font font = textWidth(Font::Size14, status) <= INNER_WIDTH ? Font::Size14 : Font::Size10;
    drawTextInBox(frame, font, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, status);
    // FILTER is lesser, so outlined, and dimmed with nothing to filter.
    if (games_.empty()) {
      ui::drawDimmedPill(frame, FILTER_LEFT, BUTTON_TOP, BUTTON_WIDTH, "FILTER");
    } else {
      ui::drawPill(frame, FILTER_LEFT, BUTTON_TOP, BUTTON_WIDTH, "FILTER", false);
    }
    // RANDOM too, and dimmed when the filter leaves no games to pick from.
    if (visible_.empty()) {
      ui::drawDimmedPill(frame, RANDOM_LEFT, BUTTON_TOP, BUTTON_WIDTH, "RANDOM");
    } else {
      ui::drawPill(frame, RANDOM_LEFT, BUTTON_TOP, BUTTON_WIDTH, "RANDOM", false);
    }
    // STATS always opens: before a sync has kept the plays, it says to sync.
    ui::drawPill(frame, STATS_LEFT, BUTTON_TOP, BUTTON_WIDTH, "STATS", false);
    if (syncRunning()) {
      ui::drawDimmedPill(frame, SYNC_LEFT, BUTTON_TOP, BUTTON_WIDTH, "SYNCING");
    } else if (netRunning()) {
      ui::drawDimmedPill(frame, SYNC_LEFT, BUTTON_TOP, BUTTON_WIDTH, "SYNC");
    } else {
      ui::drawPill(frame, SYNC_LEFT, BUTTON_TOP, BUTTON_WIDTH, "SYNC", true);
    }
  }

  // RANDOM: one of the games the filter shows, opened as a tap on its row would. It mixes the
  // chip's random number with the microsecond of the tap, as Bingo Caller does: esp_random() is
  // only truly random while the radio is on, and the radio is usually off, so the tap's timing
  // covers the rest. Nothing depends on the order of the picks, so there's no state to keep. It
  // avoids the last pick, found by its collection id as a sync may have moved it.
  TapResult pickRandom() {
    const int count = static_cast<int>(visible_.size());
    int avoid = -1;
    for (int row = 0; row < count; row++) {
      if (games_[visible_[row]].collId == lastPickCollId_) avoid = row;
    }
    const uint64_t state = bgg::mix((static_cast<uint64_t>(esp_random()) << 32) ^ static_cast<uint64_t>(micros()));
    uint64_t drawn = 0;
    const int row = bgg::randomRow(count, avoid, [&] {
      drawn++;
      return static_cast<uint32_t>(bgg::mix(state + drawn * 0xD1B54A32D192ED03ull) >> 32);
    });
    if (row < 0) return TapResult::Nothing;
    selected_ = row;
    lastPickCollId_ = games_[visible_[row]].collId;
    view_ = View::Details;
    loadCover(games_[visible_[row]]);
    return TapResult::RedrawFull;
  }

  TapResult step(int by) {
    if (view_ == View::List) return turnPage(by);
    if (view_ == View::Queue) {
      const QueueLayout layout = queueLayout();
      const int next = bgg::stepRow(shownQueuePage(layout), by, static_cast<int>(layout.pages.size()));
      if (queue_.empty() || next < 0) return TapResult::Nothing;
      queuePage_ = next;
      deleteArmed_ = false;
      return TapResult::Redraw;
    }
    if (view_ == View::Insights) {
      const int next = bgg::stepRow(insightsPage_, by, bgg::kInsightsPages);
      if (next < 0) return TapResult::Nothing;
      insightsPage_ = next;
      return TapResult::Redraw;
    }
    if (view_ == View::LogPlay) {
      const int next = bgg::stepRow(logPage_, by, logPageCount());
      if (next < 0) return TapResult::Nothing;
      logPage_ = next;
      return TapResult::Redraw;
    }
    if (view_ != View::Details) return TapResult::Nothing;
    const int next = bgg::stepRow(selected_, by, static_cast<int>(visible_.size()));
    if (next < 0) return TapResult::Nothing;
    selected_ = next;
    loadCover(games_[visible_[selected_]]);
    return TapResult::Redraw;
  }

  TapResult turnPage(int step) {
    const int next = bgg::stepRow(page_, step, pageCount());
    if (next < 0) return TapResult::Nothing;
    page_ = next;
    return TapResult::Redraw;
  }

  // How many games, "140 OF 203 GAMES" when the filter hides some, on the left, and on the
  // right which page this is, or on a game's details which game.
  void drawCaption(uint8_t* frame, bool withPage) const {
    char count[32];
    const unsigned all = static_cast<unsigned>(games_.size());
    const unsigned shown = static_cast<unsigned>(visible_.size());
    if (shown == all) {
      std::snprintf(count, sizeof(count), "%u %s", all, all == 1 ? "GAME" : "GAMES");
    } else {
      std::snprintf(count, sizeof(count), "%u OF %u %s", shown, all, all == 1 ? "GAME" : "GAMES");
    }
    ui::drawTextLeft(frame, Font::Size14, MARGIN, CAPTION_TOP, CAPTION_HEIGHT, synced_ ? count : "NOT SYNCED");
    if (visible_.empty()) return;
    char page[24];
    if (withPage) {
      std::snprintf(page, sizeof(page), "PAGE %d OF %d", page_ + 1, pageCount());
    } else {
      std::snprintf(page, sizeof(page), "GAME %d OF %u", selected_ + 1, shown);
    }
    const int width = textWidth(Font::Size14, page);
    ui::drawTextLeft(frame, Font::Size14, MARGIN + INNER_WIDTH - width, CAPTION_TOP, CAPTION_HEIGHT, page);
  }

  void drawList(uint8_t* frame) const {
    drawCaption(frame, true);
    if (visible_.empty()) {
      // Before the first sync, what to do; after one, that BGG had nothing, or the filter hides
      // everything.
      const char* text = !synced_         ? "NO GAMES YET.\n\nPUT CONFIG.TXT IN /POCKETBGG ON THE CARD, THEN TAP SYNC."
                         : games_.empty() ? "YOUR BGG COLLECTION IS EMPTY."
                                          : "NO GAMES MATCH THESE FILTERS.\n\nTAP FILTER TO CHANGE THEM.";
      const int height = wrappedHeight(Font::Size20, INNER_WIDTH, text);
      drawWrapped(frame, Font::Size20, MARGIN, LIST_TOP + (LIST_ROOM - height) / 2, INNER_WIDTH, text, Align::Center);
    }
    for (int row = firstRow(); row < endRow(); row++) {
      const bgg::Game& game = games_[visible_[row]];
      const int top = rowTop(row);
      drawRectOutline(frame, MARGIN, top, INNER_WIDTH, heights_[row], ui::HAIRLINE);
      const int nameHeight = drawWrapped(frame, NAME_FONT, MARGIN + ROW_INSET, top + ROW_PAD_TOP, NAME_WIDTH, game.name.c_str());
      char meta[64];
      bgg::describe(game, meta, sizeof(meta), false);  // the year is on the details screen
      const int metaTop = top + ROW_PAD_TOP + nameHeight;
      ui::drawTextLeft(frame, META_FONT, MARGIN + ROW_INSET, metaTop, META_HEIGHT, meta);
      drawRowDate(frame, game.lastPlayed, textWidth(META_FONT, meta), metaTop);
    }
    drawActions(frame);
  }

  // The last-played date at the right end of a row's line, in the smaller cut: "LAST 17 NOV
  // 2026", then shorter forms if the line leaves too little room, and nothing rather than
  // touching it.
  static void drawRowDate(uint8_t* frame, uint32_t lastPlayed, int metaWidth, int top) {
    if (lastPlayed == 0) return;
    char day[16], month[16], text[24];
    bgg::formatDate(lastPlayed, false, day, sizeof(day));
    bgg::formatDate(lastPlayed, true, month, sizeof(month));
    const char* forms[] = {"LAST %s", "%s"};
    const char* dates[] = {day, month};
    const int room = NAME_WIDTH - metaWidth - GAP;
    for (const char* date : dates) {
      for (const char* form : forms) {
        std::snprintf(text, sizeof(text), form, date);
        const int width = textWidth(Font::Size10, text);
        if (width <= room) {
          ui::drawTextLeft(frame, Font::Size10, MARGIN + ROW_INSET + NAME_WIDTH - width, top, META_HEIGHT, text);
          return;
        }
      }
    }
  }

  void drawDetails(uint8_t* frame, const bgg::Game& game) const {
    drawCaption(frame, false);
    if (!picture_.empty()) {
      // In the middle of the box, with a thin frame so a white cover still shows its edge.
      const int left = THUMB_LEFT + (THUMB - picture_.width) / 2;
      const int top = THUMB_TOP + (THUMB - picture_.height) / 2;
      drawRectOutline(frame, left - 2, top - 2, picture_.width + 4, picture_.height + 4, 1);
      drawIcon(frame, picture_.bits.data(), picture_.width, picture_.height, left, top);
    } else {
      // Not fetched yet, or BGG has no picture of it.
      ui::drawDimmedPill(frame, THUMB_LEFT, THUMB_TOP, THUMB, "", THUMB);
      drawTextInBox(frame, Font::Size14, THUMB_LEFT, THUMB_TOP, THUMB, THUMB,
                    bgg::picId(game.thumbnail) != 0 ? "NO COVER YET" : "NO COVER ON BGG");
    }

    // The name as large as fits in three lines, never cut short.
    Font font = Font::Size30;
    if (wrappedHeight(font, INNER_WIDTH, game.name.c_str()) > 3 * lineHeight(font)) font = Font::Size20;
    const int nameHeight = drawWrapped(frame, font, MARGIN, DETAIL_NAME_TOP, INNER_WIDTH, game.name.c_str(), Align::Center);

    char meta[64];
    bgg::describe(game, meta, sizeof(meta));
    const int metaTop = DETAIL_NAME_TOP + nameHeight + GAP;
    const Font metaFont = textWidth(Font::Size20, meta) <= INNER_WIDTH ? Font::Size20 : Font::Size14;
    drawTextInBox(frame, metaFont, MARGIN, metaTop, INNER_WIDTH, lineHeight(Font::Size20), meta);

    // Players and play time, when BGG gives them, then the id.
    char line[48];
    int lineTop = metaTop + lineHeight(Font::Size20) + 4;
    if (players(game, line, sizeof(line))) {
      drawTextInBox(frame, Font::Size14, MARGIN, lineTop, INNER_WIDTH, lineHeight(Font::Size14), line);
      lineTop += lineHeight(Font::Size14);
    }
    // When it was last played; nothing for a game with plays but no dated one yet.
    char date[16];
    bgg::formatDate(game.lastPlayed, false, date, sizeof(date));
    if (game.lastPlayed != 0 || game.plays == 0) {
      if (game.lastPlayed != 0) {
        std::snprintf(line, sizeof(line), "LAST PLAYED %s", date);
      } else {
        std::snprintf(line, sizeof(line), "NEVER PLAYED");
      }
      drawTextInBox(frame, Font::Size14, MARGIN, lineTop, INNER_WIDTH, lineHeight(Font::Size14), line);
      lineTop += lineHeight(Font::Size14);
    }
    std::snprintf(line, sizeof(line), "BGG ID %u", static_cast<unsigned>(game.id));
    drawTextInBox(frame, Font::Size14, MARGIN, lineTop, INNER_WIDTH, lineHeight(Font::Size14), line);
    lineTop += lineHeight(Font::Size14) + GAP;
    // BGG asks apps that use its data to say so.
    drawTextInBox(frame, Font::Size10, MARGIN, lineTop, INNER_WIDTH, lineHeight(Font::Size10), "POWERED BY BGG");

    if (!queue_.empty()) {
      char waiting[48];
      std::snprintf(waiting, sizeof(waiting), "%u %s WAITING TO UPLOAD", static_cast<unsigned>(queue_.size()),
                    queue_.size() == 1 ? "PLAY" : "PLAYS");
      drawTextInBox(frame, Font::Size14, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, waiting);
    }
    ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "LOG PLAY", true);
    ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "UPLOAD", false);
  }

  // "2-7 PLAYERS  -  30 MIN", or as much of it as BGG gave. False if it gave none.
  static bool players(const bgg::Game& game, char* out, size_t size) {
    char who[24] = "", time[16] = "";
    if (game.minPlayers > 0 && game.maxPlayers > game.minPlayers) {
      std::snprintf(who, sizeof(who), "%d-%d PLAYERS", game.minPlayers, game.maxPlayers);
    } else if (game.minPlayers > 0) {
      std::snprintf(who, sizeof(who), "%d %s", game.minPlayers, game.minPlayers == 1 ? "PLAYER" : "PLAYERS");
    }
    if (game.playTime > 0) std::snprintf(time, sizeof(time), "%u MIN", static_cast<unsigned>(game.playTime));
    if (who[0] == '\0' && time[0] == '\0') return false;
    std::snprintf(out, size, "%s%s%s", who, who[0] != '\0' && time[0] != '\0' ? "  -  " : "", time);
    return true;
  }

  std::vector<bgg::Game> games_;  // the collection, from the card or the last sync
  bool loaded_ = false;
  bool synced_ = false;      // there's a collection, even an empty one
  uint32_t syncedAt_ = 0;    // when, in seconds since 1970 UTC
  bool saveFailed_ = false;
  bgg::Filter filter_;  // owned only until the player chooses
  bool filterSaveFailed_ = false;
  std::vector<int> visible_;  // positions in games_ that the filter lets through
  View view_ = View::List;
  uint32_t lastPickCollId_ = 0;  // the last RANDOM game's collection id, 0 before any
  bool needsRefresh_ = false;  // the order by last played is out of date, to redo on leaving
  std::vector<int> heights_;  // each row's height, measured once
  std::vector<int> pages_;    // the first row of each page
  int page_ = 0;
  int selected_ = -1;  // the row, in visible_, whose details are showing
  Sync sync_ = Sync::Never;
  bgg::ConfigError configError_ = bgg::ConfigError::None;
  bgg::Config config_;         // the token is wiped as soon as it's in the header
  std::string url_;            // these three must outlive the download
  std::string authorization_;  // "Bearer <token>", wiped when the request ends
  std::string answer_;               // the download task's alone until it ends
  std::atomic<size_t> received_{0};  // answer_'s size, safe to read from loop() meanwhile
  size_t shownBytes_ = 0;
  int status_ = 0;
  int attempt_ = 0;
  uint32_t waitStartMs_ = 0;
  std::string bgError_;
  Phase phase_ = Phase::Collection;
  std::string username_;   // kept for the plays pages; the token is only in authorization_
  bgg::LastPlayed latest_;  // each game's latest play, from the pages read so far
  int playsPage_ = 0;
  int playsPages_ = 0;  // 0 until the first page says how many
  bool waitingForBgg_ = false;  // a wait after 202, not the pause between pages
  bgg::Picture picture_;  // the open game's cover, 1-bit, about 5 KB
  // The covers this sync fetches, and how it's going.
  struct Cover {
    uint32_t gameId;
    uint32_t pic;
    std::string url;
  };
  std::vector<Cover> covers_;
  int coverAt_ = 0;
  int coversFetched_ = 0;
  int coversFailed_ = 0;
  int coversUnanswered_ = 0;  // one after another
  uint32_t coversStartMs_ = 0;
  uint32_t coverStartMs_ = 0;
  uint32_t lastCoverDrawMs_ = 0;
  bgg::PlayerCounts playerCounts_;  // everyone in the plays read so far, for the regulars
  bgg::HistoryBuilder history_;     // every play read so far, saved once the last page has come
  // STATS while it's open: the saved plays, the periods to step through (all time, then each
  // year with plays), and the figures for the one shown.
  bgg::PlayHistory shownHistory_;
  bool insightsLoaded_ = false;
  std::vector<int> periods_;
  int period_ = 0;
  int insightsPage_ = 0;
  bgg::Insights insights_;
  // Logging a play: the plays waiting to upload, and the screen's state while it's open.
  std::vector<bgg::PlayLog> queue_;
  bool queueSaveFailed_ = false;
  // The PLAYS WAITING list, and the play LOG PLAY is editing, or -1 for a new one.
  int queuePage_ = 0;
  int queueSelected_ = -1;
  bool deleteArmed_ = false;
  int editing_ = -1;
  std::vector<Candidate> candidates_;
  uint32_t logGameId_ = 0;
  std::string logGameName_;  // a copy, as a sync may replace games_ meanwhile
  int logYear_ = 2026;
  int logMonth_ = 1;
  int logDay_ = 1;
  bool todayKnown_ = false;
  uint32_t todayNumber_ = 0;
  int logPage_ = 0;
  const char* logMessage_ = nullptr;  // why SAVE didn't, until the next tap
  // The BGG login: whose it is, read from the card, and a login under way.
  Login login_ = Login::None;
  bool logOutArmed_ = false;  // LOG OUT was tapped once, and shows LOG OUT? until the next tap
  std::string loggedInAs_;  // empty when not logged in
  std::string loginUser_;   // config.txt's username, for the login being typed
  std::string loginBody_;   // holds the password: wiped when the request ends
  std::vector<char> setCookies_;  // the answer's Set-Cookie values, the download task's until it ends
  // Uploading: the login's cookies, wiped when it ends, and the play being sent.
  Upload upload_ = Upload::None;
  bool showUpload_ = false;  // the status line tells of the upload, not the login
  std::string cookie_;
  std::string playBody_;
  int uploaded_ = 0;
  int uploadTotal_ = 0;
};

}  // namespace

App& pocketBggApp() {
  static PocketBgg app;
  return app;
}
