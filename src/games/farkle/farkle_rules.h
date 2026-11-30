#pragma once

#include <cstdint>

// Farkle's scoring, with no screen, card or state: what a set of dice is worth. Standard library
// only, so it's tested on the PC.
//
//   a single 1                  100
//   a single 5                  50
//   three of a kind             100 x the face, and three 1s 1,000
//   four, five or six of a kind three of a kind's value x 2, x 4 or x 8
//   a straight, 1 to 6          1,500
//   three pairs                 750
//
// A set scores only if every die in it scores: 1, 1, 2 is worth nothing, because the 2 doesn't.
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

inline int kindValue(int face, int count) {
  const int three = face == 1 ? 1000 : face * 100;
  return three << (count - 3);  // x1, x2, x4, x8
}

inline bool isStraight(const int* counts) {
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] != 1) return false;
  }
  return true;
}

inline bool isThreePairs(const int* counts) {
  int pairs = 0;
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] == 2) pairs++;
    else if (counts[f] != 0) return false;
  }
  return pairs == 3;
}

// What these dice are worth set aside together, or 0 if any of them doesn't score.
inline int scoreSelection(const uint8_t* faces, int n) {
  if (n <= 0 || n > kDice) return 0;
  int counts[kFaces + 1];
  countFaces(faces, n, counts);
  int total = 0;
  for (int f = 1; f <= kFaces; f++) total += counts[f];
  if (total != n) return 0;  // a face out of range
  if (n == kDice && isStraight(counts)) return 1500;
  if (n == kDice && isThreePairs(counts)) return 750;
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
    if (counts[f] != 0) return 0;
  }
  return score;
}

// Whether a roll has anything to set aside. False is a Farkle.
inline bool rollScores(const uint8_t* faces, int n) {
  int counts[kFaces + 1];
  countFaces(faces, n, counts);
  if (counts[1] > 0 || counts[5] > 0) return true;
  for (int f = 1; f <= kFaces; f++) {
    if (counts[f] >= 3) return true;
  }
  return n == kDice && (isStraight(counts) || isThreePairs(counts));
}

// Whether one die of a roll can be part of a scoring set: a 1 or a 5, one of three or more alike,
// or one of a six-dice straight or three pairs.
inline bool canScore(const uint8_t* faces, int n, int index) {
  if (index < 0 || index >= n) return false;
  int counts[kFaces + 1];
  countFaces(faces, n, counts);
  const int face = faces[index];
  if (face < 1 || face > kFaces) return false;
  if (face == 1 || face == 5 || counts[face] >= 3) return true;
  return n == kDice && (isStraight(counts) || isThreePairs(counts));
}

}  // namespace farkle
