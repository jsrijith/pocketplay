#include "hearts_save.h"

namespace hearts {

namespace {

constexpr int HANDS_AT = 0;
constexpr int TRICK_AT = 56;
constexpr int TOTAL_AT = 62;
constexpr int TAKEN_AT = 70;
constexpr int TRICKS_WON_AT = 74;
constexpr int VOIDS_AT = 78;
constexpr int PLAYED_AT = 82;
constexpr int PASSING_AT = 89;
constexpr int RECEIVED_AT = 105;
constexpr int TURN_AT = 121;
constexpr int PHASE_AT = 122;
constexpr int BROKEN_AT = 123;
constexpr int TRICK_NUMBER_AT = 124;
constexpr int HAND_NUMBER_AT = 125;
constexpr int LAST_AT = 127;
static_assert(LAST_AT + 18 == static_cast<int>(GAME_BYTES), "the layout fills GAME_BYTES");

// A total never reaches this in a saved game: the game ends at 100, and its save
// is erased then. 100 + 26 is the most a finished game can show.
constexpr int MOST_POINTS = kTargetScore + kMoonPoints;

void put16(uint8_t* out, int value) {
  out[0] = static_cast<uint8_t>(value >> 8);
  out[1] = static_cast<uint8_t>(value);
}

int get16(const uint8_t* in) { return in[0] << 8 | in[1]; }

// A real card: a rank of 0..12 and nothing above the suit bits.
bool isCard(uint8_t card) { return card < 0x40 && cards::rankOf(card) < cards::kRanks; }

void packCards(const uint8_t* cardsIn, int count, uint8_t* out) {
  for (int i = 0; i < count; ++i) out[i] = cardsIn[i];
}

}  // namespace

void packGame(const Game& game, uint8_t* out) {
  for (size_t i = 0; i < GAME_BYTES; ++i) out[i] = 0;
  for (int s = 0; s < kSeats; ++s) {
    uint8_t* hand = out + HANDS_AT + s * (1 + kHandSize);
    hand[0] = game.hands[s].count;
    for (int i = 0; i < kHandSize; ++i) hand[1 + i] = i < game.hands[s].count ? game.hands[s].cards[i] : kNoCard;

    out[TRICK_AT + s] = game.trick.played[s];
    put16(out + TOTAL_AT + s * 2, game.total[s]);
    out[TAKEN_AT + s] = static_cast<uint8_t>(game.taken[s]);
    out[TRICKS_WON_AT + s] = game.tricksWon[s];
    uint8_t voids = 0;
    for (int suit = 0; suit < cards::kSuits; ++suit) {
      if (game.voidShown[s][suit]) voids |= static_cast<uint8_t>(1 << suit);
    }
    out[VOIDS_AT + s] = voids;

    packCards(game.passing[s], kPassCount, out + PASSING_AT + s * kPassCount);
    out[PASSING_AT + kSeats * kPassCount + s] = game.passingCount[s];
    packCards(game.received[s], kPassCount, out + RECEIVED_AT + s * kPassCount);
    out[RECEIVED_AT + kSeats * kPassCount + s] = game.receivedCount[s];

    out[LAST_AT + s] = static_cast<uint8_t>(game.lastHand.taken[s]);
    out[LAST_AT + 4 + s] = static_cast<uint8_t>(game.lastHand.scored[s]);
    put16(out + LAST_AT + 8 + s * 2, game.lastHand.total[s]);
  }
  out[TRICK_AT + 4] = static_cast<uint8_t>(game.trick.leader);
  out[TRICK_AT + 5] = game.trick.count;
  for (int i = 0; i < cards::kDeck; ++i) {
    if (game.played[i]) out[PLAYED_AT + i / 8] |= static_cast<uint8_t>(1 << (i % 8));
  }
  out[TURN_AT] = static_cast<uint8_t>(game.turn);
  out[PHASE_AT] = static_cast<uint8_t>(game.phase);
  out[BROKEN_AT] = game.heartsBroken ? 1 : 0;
  out[TRICK_NUMBER_AT] = game.trickNumber;
  put16(out + HAND_NUMBER_AT, game.handNumber);
  out[LAST_AT + 16] = game.lastHand.moon ? 1 : 0;
  out[LAST_AT + 17] = static_cast<uint8_t>(game.lastHand.shooter);
}

bool unpackGame(const uint8_t* data, size_t size, Game& game) {
  if (size != GAME_BYTES) return false;
  Game read;

  for (int s = 0; s < kSeats; ++s) {
    const uint8_t* hand = data + HANDS_AT + s * (1 + kHandSize);
    if (hand[0] > kHandSize) return false;
    read.hands[s].clear();
    for (int i = 0; i < hand[0]; ++i) {
      if (!isCard(hand[1 + i]) || read.hands[s].has(hand[1 + i])) return false;
      read.hands[s].add(hand[1 + i]);  // keeps the hand sorted, whatever order it came in
    }

    const uint8_t onTable = data[TRICK_AT + s];
    if (onTable != kNoCard && !isCard(onTable)) return false;
    read.trick.played[s] = onTable;

    read.total[s] = get16(data + TOTAL_AT + s * 2);
    if (read.total[s] >= kTargetScore) return false;  // the game would have ended
    read.taken[s] = data[TAKEN_AT + s];
    read.tricksWon[s] = data[TRICKS_WON_AT + s];
    const uint8_t voids = data[VOIDS_AT + s];
    if (voids > 0x0F) return false;
    for (int suit = 0; suit < cards::kSuits; ++suit) read.voidShown[s][suit] = (voids >> suit) & 1;

    read.passingCount[s] = data[PASSING_AT + kSeats * kPassCount + s];
    read.receivedCount[s] = data[RECEIVED_AT + kSeats * kPassCount + s];
    if (read.passingCount[s] > kPassCount || read.receivedCount[s] > kPassCount) return false;
    for (int i = 0; i < kPassCount; ++i) {
      read.passing[s][i] = data[PASSING_AT + s * kPassCount + i];
      read.received[s][i] = data[RECEIVED_AT + s * kPassCount + i];
      if (i < read.passingCount[s] && !read.hands[s].has(read.passing[s][i])) return false;
      if (i < read.receivedCount[s] && !isCard(read.received[s][i])) return false;
    }

    read.lastHand.taken[s] = data[LAST_AT + s];
    read.lastHand.scored[s] = data[LAST_AT + 4 + s];
    read.lastHand.total[s] = get16(data + LAST_AT + 8 + s * 2);
    if (read.lastHand.taken[s] > kMoonPoints || read.lastHand.scored[s] > kMoonPoints) return false;
    // Totals only move when a hand is scored, so the last hand ended on these.
    if (read.lastHand.total[s] != read.total[s]) return false;
  }

  if (data[TRICK_AT + 4] >= kSeats || data[TRICK_AT + 5] > kSeats) return false;
  read.trick.leader = static_cast<Seat>(data[TRICK_AT + 4]);
  read.trick.count = data[TRICK_AT + 5];
  for (int i = 0; i < cards::kDeck; ++i) read.played[i] = (data[PLAYED_AT + i / 8] >> (i % 8)) & 1;
  if (data[PLAYED_AT + 6] >> 4 != 0) return false;  // bits past the 52nd card

  if (data[TURN_AT] >= kSeats) return false;
  read.turn = static_cast<Seat>(data[TURN_AT]);
  // A finished game is never saved, so GameOver isn't a phase a save can hold.
  if (data[PHASE_AT] > static_cast<uint8_t>(Phase::HandOver)) return false;
  read.phase = static_cast<Phase>(data[PHASE_AT]);
  if (data[BROKEN_AT] > 1) return false;
  read.heartsBroken = data[BROKEN_AT] == 1;
  read.trickNumber = data[TRICK_NUMBER_AT];
  read.handNumber = static_cast<uint16_t>(get16(data + HAND_NUMBER_AT));

  if (data[LAST_AT + 16] > 1 || data[LAST_AT + 17] >= kSeats) return false;
  read.lastHand.moon = data[LAST_AT + 16] == 1;
  read.lastHand.shooter = static_cast<Seat>(data[LAST_AT + 17]);

  if (!isConsistent(read)) return false;
  game = read;
  return true;
}

void recordGame(Record& record, const Game& game, int place) {
  if (record.played < 0xFFFF) record.played++;
  if (place == 1 && record.won < 0xFFFF) record.won++;
  if (record.bestPlace == 0 || place < record.bestPlace) record.bestPlace = place;
  record.hasLast = true;
  for (int s = 0; s < kSeats; ++s) record.lastTotal[s] = game.total[s];
}

void packRecord(const Record& record, uint8_t* out) {
  put16(out, record.played);
  put16(out + 2, record.won);
  out[4] = static_cast<uint8_t>(record.bestPlace);
  out[5] = record.sharp ? 1 : 0;
  out[6] = record.hasLast ? 1 : 0;
  for (int s = 0; s < kSeats; ++s) put16(out + 7 + s * 2, record.hasLast ? record.lastTotal[s] : 0);
}

bool unpackRecord(const uint8_t* data, size_t size, Record& record) {
  if (size != RECORD_BYTES) return false;
  Record read;
  read.played = get16(data);
  read.won = get16(data + 2);
  read.bestPlace = data[4];
  if (read.won > read.played || read.bestPlace > kSeats) return false;
  if ((read.played == 0) != (read.bestPlace == 0)) return false;
  if (data[5] > 1 || data[6] > 1) return false;
  read.sharp = data[5] == 1;
  read.hasLast = data[6] == 1;
  if (read.hasLast != (read.played > 0)) return false;
  for (int s = 0; s < kSeats; ++s) {
    read.lastTotal[s] = get16(data + 7 + s * 2);
    if (read.lastTotal[s] > MOST_POINTS) return false;
  }
  record = read;
  return true;
}

}  // namespace hearts
