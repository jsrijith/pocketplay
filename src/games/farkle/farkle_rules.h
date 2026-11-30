#pragma once

#include <cstdint>

// Farkle's scoring, with no screen, card or state: what a set of dice is worth. Standard library
// only, so it's tested on the PC. The values are the boxed game's, with flat values for four, five
// and six of a kind rather than the doubling some versions use:
//
//   a single 1                      100
//   a single 5                      50
//   three of a kind                 100 x the face, and three 1s 300
//   four of a kind                  1,000
//   five of a kind                  2,000
//   six of a kind                   3,000
//   a straight, 1 to 6              1,500
//   three pairs                     1,500
//   four of a kind and a pair       1,500
//   two triplets                    2,500
//
// A set scores only if every die in it scores: 1, 1, 2 is worth nothing, because the 2 doesn't.
// Six dice that can be read two ways score the better: 1, 1, 1, 1, 5, 5 is a four of a kind and a
// pair, 1,500, rather than 1,000 and two 5s.
namespace farkle {

constexpr int kDice = 6;
constexpr int kFaces = 6;

// How many of each face, by face 1..6. Faces out of range count as nothing.
inline void countFaces(const uint8_t* faces, int n, int* counts) {
  for (int f = 0; f <= kFaces; f++) counts[f] = 0;
  for (int i = 0; i < n; i++) {
    if (faces[i] >= 1 && faces[i] <= kFaces) counts[faces[i]]++;
  }
}

// Three or more alike, scored together.
inline int kindValue(int face, int count) {
  switch (count) {
    case 3:
      return face == 1 ? 300 : face * 100;  // three 1s are three single 1s
    case 4:
      return 1000;
    case 5:
      return 2000;
    case 6:
      return 3000;
  }
  return 0;
}

inline bool isStraight(const int* counts) {
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] != 1) return false;
  }
  return true;
}

// Three different pairs.
inline bool isThreePairs(const int* counts) {
  int pairs = 0;
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] == 2) pairs++;
    else if (counts[f] != 0) return false;
  }
  return pairs == 3;
}

inline bool isFourAndPair(const int* counts) {
  bool four = false, pair = false;
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] == 4) four = true;
    else if (counts[f] == 2) pair = true;
    else if (counts[f] != 0) return false;
  }
  return four && pair;
}

inline bool isTwoTriplets(const int* counts) {
  int triplets = 0;
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] == 3) triplets++;
    else if (counts[f] != 0) return false;
  }
  return triplets == 2;
}

// What six dice score as one hand, or 0 if they aren't one.
inline int sixDiceHand(const int* counts) {
  if (isTwoTriplets(counts)) return 2500;
  if (isStraight(counts) || isThreePairs(counts) || isFourAndPair(counts)) return 1500;
  return 0;
}

// What these dice are worth set aside together, or 0 if any of them doesn't score.
inline int scoreSelection(const uint8_t* faces, int n) {
  if (n <= 0 || n > kDice) return 0;
  int counts[kFaces + 1];
  countFaces(faces, n, counts);
  int total = 0;
  for (int f = 1; f <= kFaces; f++) total += counts[f];
  if (total != n) return 0;  // a face out of range
  const int hand = n == kDice ? sixDiceHand(counts) : 0;
  // Read as sets of three or more, then single 1s and 5s.
  int score = 0;
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] >= 3) {
      score += kindValue(f, counts[f]);
      counts[f] = 0;
    }
  }
  score += counts[1] * 100 + counts[5] * 50;
  counts[1] = counts[5] = 0;
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] != 0) score = 0;
  }
  return hand > score ? hand : score;
}

// Whether a roll has anything to set aside. False is a Farkle.
inline bool rollScores(const uint8_t* faces, int n) {
  int counts[kFaces + 1];
  countFaces(faces, n, counts);
  if (counts[1] > 0 || counts[5] > 0) return true;
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] >= 3) return true;
  }
  return n == kDice && sixDiceHand(counts) > 0;
}

// Whether one die of a roll can be part of a scoring set: a 1 or a 5, one of three or more alike,
// or one of six dice that make a hand together: a straight, three pairs, or four alike and a pair.
inline bool canScore(const uint8_t* faces, int n, int index) {
  if (index < 0 || index >= n) return false;
  int counts[kFaces + 1];
  countFaces(faces, n, counts);
  const int face = faces[index];
  if (face < 1 || face > kFaces) return false;
  if (face == 1 || face == 5 || counts[face] >= 3) return true;
  return n == kDice && sixDiceHand(counts) > 0;
}

}  // namespace farkle
