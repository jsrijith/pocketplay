// Sensei Duel with no panel: the cards and their colours, a fair deal of five different cards, the
// colours choosing who goes first, picking and swapping a card, UNDO back to the deal, END, the save, and the layout,
// with PLAYER 2's half turned to face the other side of the table.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "senseiduel_cards.h"
#include "senseiduel_layout.h"
#include "senseiduel_rules.h"
#include "senseiduel_save.h"

using namespace senseiduel;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

std::set<int> cardsOf(const State& s) {
  return {s.hand[0][0], s.hand[0][1], s.hand[1][0], s.hand[1][1], s.common};
}

void checkCards() {
  std::set<std::string> names;
  int base = 0;
  for (const Card& c : kDeck) {
    check(names.insert(c.name).second, "every card has its own name");
    check(std::strlen(c.pattern) == 25 && c.pattern[12] == '#', "a pattern is 5 x 5 with the piece in the middle");
    int moves = 0;
    for (int i = 0; i < 25; i++) {
      check(c.pattern[i] == '.' || c.pattern[i] == 'o' || (i == 12 && c.pattern[i] == '#'), "a pattern holds only moves and the piece");
      moves += c.pattern[i] == 'o';
    }
    check(moves >= 2 && moves <= 4, "a card has two to four moves");
    base += c.deck == Deck::Base;
  }
  check(base == 16 && kCards - base == 16, "16 cards in each deck");
  int red[2] = {};
  for (const Card& c : kDeck) red[c.deck == Deck::Base ? 0 : 1] += c.colour == Colour::Red;
  check(red[0] == 8 && red[1] == 8, "half of each deck is red");
}

void checkDeal() {
  // Five different cards, every time, from both decks.
  constexpr int kDeals = 64000;
  int count[5][kCards] = {};
  int expansion = 0;
  for (int d = 0; d < kDeals; d++) {
    State s;
    check(deal(s, 0x1234567ULL * static_cast<uint64_t>(d) + 99) == Change::NewGame, "DEAL starts a game");
    const std::set<int> cards = cardsOf(s);
    if (cards.size() != 5) check(false, "five different cards");
    const uint8_t slots[5] = {s.hand[0][0], s.hand[0][1], s.hand[1][0], s.hand[1][1], s.common};
    for (int k = 0; k < 5; k++) {
      if (slots[k] >= kCards) {
        check(false, "a real card");
        continue;
      }
      count[k][slots[k]]++;
      expansion += kDeck[slots[k]].deck == Deck::Expansion;
    }
    if (d == 0) check(s.phase == Phase::Choosing && s.historyCount == 0 && s.selected == -1, "a deal waits for who goes first");
  }
  // Every card in every slot about 1/32 of the time: 2000 expected, so 5 sigma is about 220.
  const double expected = kDeals / static_cast<double>(kCards);
  const double sigma = std::sqrt(expected * (1 - 1.0 / kCards));
  double worst = 0;
  for (int k = 0; k < 5; k++) {
    for (int c = 0; c < kCards; c++) worst = std::fmax(worst, std::fabs(count[k][c] - expected));
  }
  std::printf("deal: worst card-in-slot count is %.1f sigma from fair\n", worst / sigma);
  check(worst < 5 * sigma, "every card is equally likely in every slot");
  check(std::fabs(expansion - kDeals * 5 / 2.0) < 5 * std::sqrt(kDeals * 5 / 4.0), "half the cards dealt come from the expansion");

  Rng rng{7};
  for (int k = 0; k < 1000; k++) {
    const int r = rng.below(3);
    if (r < 0 || r > 2) check(false, "below() stays below");
  }
}

void checkTurns() {
  State s;
  deal(s, 42);
  const State dealt = s;
  check(select(s, 0, 0) == Change::None && swap(s, 0) == Change::None && undo(s) == Change::None, "nothing happens before the colours");
  const Colour commonColour = kDeck[s.common].colour;
  const Colour otherColour = commonColour == Colour::Red ? Colour::Blue : Colour::Red;
  check(chooseColour(s, 2, commonColour) == Change::None, "there are only two players");
  check(chooseColour(s, 1, commonColour) == Change::Move && s.phase == Phase::Playing && s.mover == 1 && s.first == 1,
        "PLAYER 2 has the common card's colour, so goes first");
  check(colourOf(s, 1) == commonColour && colourOf(s, 0) == otherColour, "and PLAYER 1 has the other colour");
  check(chooseColour(s, 0, otherColour) == Change::None, "and only once");

  check(select(s, 0, 0) == Change::None, "PLAYER 1 can't pick on PLAYER 2's turn");
  check(!canSwap(s, 1) && swap(s, 1) == Change::None, "SWAP needs a card picked");
  check(select(s, 1, 2) == Change::None, "there are two cards in a hand");
  check(select(s, 1, 1) == Change::View && s.selected == 1 && canSwap(s, 1) && !canSwap(s, 0), "PLAYER 2 picks a card");
  check(select(s, 1, 1) == Change::View && s.selected == -1, "and lets it go");
  check(select(s, 1, 0) == Change::View && select(s, 1, 1) == Change::View && s.selected == 1, "picking the other moves the pick");
  check(swap(s, 0) == Change::None, "only the mover's SWAP works");

  const uint8_t picked = s.hand[1][1];
  const uint8_t common = s.common;
  check(swap(s, 1) == Change::Move, "SWAP");
  check(s.hand[1][1] == common && s.common == picked && s.mover == 0 && s.selected == -1, "the cards change places and the turn passes");
  check(cardsOf(s) == cardsOf(dealt), "the same five cards stay in play");

  // A few turns, then UNDO all the way back.
  for (int t = 0; t < 9; t++) {
    select(s, s.mover, t % 2);
    swap(s, s.mover);
  }
  check(s.historyCount == 10 && s.mover == 1, "ten swaps, PLAYER 2 to move again");
  for (int t = 0; t < 10; t++) check(undo(s) == Change::Move, "UNDO a swap");
  check(s.mover == 1 && std::memcmp(s.hand, dealt.hand, sizeof(s.hand)) == 0 && s.common == dealt.common, "back to the deal, PLAYER 2 to move");
  check(undo(s) == Change::Move && s.phase == Phase::Choosing, "one more UNDO asks the colours again");
  check(undo(s) == Change::None && !canUndo(s), "and UNDO stops there");
  check(chooseColour(s, 0, commonColour) == Change::Move && s.mover == 0, "this time PLAYER 1 has the common card's colour");
  check(undo(s) == Change::Move && chooseColour(s, 0, otherColour) == Change::Move && s.mover == 1, "and the other way round, PLAYER 2 starts");

  // A pick is let go by UNDO.
  select(s, 1, 0);
  swap(s, 1);
  select(s, 0, 1);
  check(undo(s) == Change::Move && s.selected == -1, "UNDO lets go of a pick");

  // UNDO keeps the newest swaps past its limit, and who moves still agrees.
  State many;
  deal(many, 5);
  chooseColour(many, 0, kDeck[many.common].colour);
  for (int t = 0; t < kHistory + 31; t++) {
    select(many, many.mover, t % 2);
    swap(many, many.mover);
  }
  check(many.historyCount == kHistory && many.mover == (many.first ^ (many.historyCount & 1)), "UNDO holds its limit");
  for (int t = 0; t < kHistory; t++) undo(many);
  check(many.historyCount == 0 && many.mover == many.first && many.phase == Phase::Playing, "and steps back through all it holds");

  // Whoever has the common card's colour goes first, for every deal and either choice.
  for (int d = 0; d < 200; d++) {
    State g;
    deal(g, 1000 + static_cast<uint64_t>(d));
    chooseColour(g, d % 2, d % 3 ? Colour::Red : Colour::Blue);
    if (colourOf(g, g.mover) != kDeck[g.common].colour) check(false, "the starter has the common card's colour");
  }

  check(endGame(s) == Change::NewGame && s.phase == Phase::Start && endGame(s) == Change::None, "END goes back to the start");
}

void checkSave() {
  State s;
  deal(s, 77);
  uint8_t data[SAVE_MAX];
  State back;
  size_t size = pack(s, data);
  check(unpack(SAVE_VERSION, data, size, back) && back.phase == Phase::Choosing && cardsOf(back) == cardsOf(s), "a deal waiting for who goes first loads");

  chooseColour(s, 0, Colour::Blue);
  for (int t = 0; t < 5; t++) {
    select(s, s.mover, (t * 3) % 2);
    swap(s, s.mover);
  }
  select(s, s.mover, 0);
  size = pack(s, data);
  check(size == SAVE_HEADER + 5 && size <= 512, "the save fits");
  check(unpack(SAVE_VERSION, data, size, back), "a game loads");
  check(back.phase == Phase::Playing && back.mover == s.mover && back.first == s.first && back.red == s.red && s.red == 1 && std::memcmp(back.hand, s.hand, sizeof(s.hand)) == 0 &&
            back.common == s.common && back.historyCount == 5 && std::memcmp(back.history, s.history, 5) == 0,
        "the cards, the turn and the swaps come back");
  check(back.selected == -1, "a pick isn't kept");
  for (int t = 0; t < 5; t++) undo(back);
  State fresh;
  deal(fresh, 77);
  check(std::memcmp(back.hand, fresh.hand, sizeof(fresh.hand)) == 0 && back.common == fresh.common, "UNDO after a load goes back to the deal");

  // Full history fits.
  State full;
  deal(full, 3);
  chooseColour(full, 1, Colour::Red);
  for (int t = 0; t < kHistory + 5; t++) {
    select(full, full.mover, t % 2);
    swap(full, full.mover);
  }
  const size_t fullSize = pack(full, data);
  check(fullSize == SAVE_MAX && fullSize <= 512 && unpack(SAVE_VERSION, data, fullSize, back) && back.historyCount == kHistory, "a full history saves and loads");

  // Damage is refused and changes nothing.
  size = pack(s, data);
  State keep;
  keep.common = 31;
  auto refused = [&](uint8_t version, const uint8_t* bytes, size_t n, const char* what) {
    check(!unpack(version, bytes, n, keep) && keep.common == 31 && keep.phase == Phase::Start, what);
  };
  uint8_t bad[SAVE_MAX];
  refused(1, data, size, "a save from before the colours isn't loaded");
  refused(3, data, size, "another version is refused");
  refused(SAVE_VERSION, data, size - 1, "a short save is refused");
  refused(SAVE_VERSION, data, 4, "a cut header is refused");
  auto damaged = [&](int at, uint8_t value, const char* what) {
    std::memcpy(bad, data, size);
    bad[at] = value;
    refused(SAVE_VERSION, bad, size, what);
  };
  damaged(0, static_cast<uint8_t>(Phase::Start), "the start screen isn't a save");
  damaged(0, 3, "an unknown phase is refused");
  damaged(1, 2, "a third first player is refused");
  damaged(2, 2, "a third mover is refused");
  damaged(2, static_cast<uint8_t>(s.mover ^ 1), "a mover that disagrees with the swaps is refused");
  damaged(3, 2, "a third red player is refused");
  damaged(4, kCards, "a card past the deck is refused");
  damaged(5, data[4], "a card twice is refused");
  damaged(8, data[6], "the common card in a hand too is refused");
  damaged(static_cast<int>(SAVE_HEADER), 2, "a third slot is refused");
  std::memcpy(bad, data, size);
  bad[SAVE_HEADER - 1] = kHistory + 1;
  refused(SAVE_VERSION, bad, SAVE_HEADER + kHistory + 1 <= SAVE_MAX ? SAVE_HEADER + kHistory + 1 : size, "too many swaps are refused");
  State choosing;
  deal(choosing, 9);
  const size_t n = pack(choosing, bad);
  bad[SAVE_HEADER - 1] = 1;
  bad[n] = 0;
  refused(SAVE_VERSION, bad, n + 1, "swaps before who goes first are refused");
}

void checkLayout() {
  const Rect parts[] = {handCard(0), handCard(1), statusBox(), actionPill()};
  for (const Rect& r : parts) {
    check(r.x >= kMargin && r.x + r.w <= kScreenWidth - kMargin && r.y + r.h <= kScreenHeight - kBottom, "PLAYER 1's half fits the margins");
    const Rect t = turned(r);
    check(t.y >= kContentTop && t.y + t.h <= kMiddleTop && t.x >= kMargin && t.x + t.w <= kScreenWidth - kMargin, "PLAYER 2's half sits between the band and the middle");
  }
  check(commonCard().y - kMiddleTop >= 4 && kHalfTop - (commonCard().y + commonCard().h) >= 4, "the common card keeps a gap from both halves");
  const Rect middle[] = {commonCard(), undoPill(), endPill(), askBox(), noPill(), yesPill()};
  for (const Rect& r : middle) check(r.y >= kMiddleTop && r.y + r.h <= kHalfTop, "the middle stays between the halves");
  const Rect c = commonCard();
  const Rect tc = turned(c);
  check(tc.x == c.x && tc.y == c.y, "the common card turns onto itself");
  check(undoPill().x + undoPill().w <= c.x && endPill().x >= c.x + c.w, "UNDO and END sit beside the common card");
  check(5 * kCell <= kCardWidth && kGridTop + 5 * kCell <= kCardHeight, "a grid fits its card");

  // A tap on each player's pieces finds them, and never the other player's.
  for (int player = 0; player < 2; player++) {
    const HalfTap want[] = {HalfTap::Card0, HalfTap::Card1, HalfTap::Status, HalfTap::Action};
    const Rect rects[] = {handCard(0), handCard(1), statusBox(), actionPill()};
    for (int k = 0; k < 4; k++) {
      const Rect r = forPlayer(player, rects[k]);
      const int x = r.x + r.w / 3;
      const int y = r.y + r.h / 4;
      check(halfTapAt(player, x, y) == want[k], "a tap finds the piece of its own half");
      check(halfTapAt(1 - player, x, y) == HalfTap::Nothing, "and not the other player's");
    }
    check(halfTapAt(player, c.x + c.w / 2, c.y + c.h / 2) == HalfTap::Nothing, "the common card is in no half");
  }
  // PLAYER 2's first card is across the table from PLAYER 1's: the far side, turned.
  check(forPlayer(1, handCard(0)).x == handCard(1).x, "PLAYER 2's first card is on their own left");
}

}  // namespace

int main() {
  checkCards();
  checkDeal();
  checkTurns();
  checkSave();
  checkLayout();
  if (failures) {
    std::printf("senseiduel: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("senseiduel: all passed\n");
  return 0;
}
