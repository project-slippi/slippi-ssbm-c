#ifndef SLIPPI_CSS_RANK_INFO_H
#define SLIPPI_CSS_RANK_INFO_H

#include "../../../Common.h"
#include "../../../ExiSlippi.h"

// ENUMS
typedef enum SlippiRank : u8 {
  RANK_UNRANKED = 0,
  RANK_BRONZE_1,
  RANK_BRONZE_2,
  RANK_BRONZE_3,
  RANK_SILVER_1,
  RANK_SILVER_2,
  RANK_SILVER_3,
  RANK_GOLD_1,
  RANK_GOLD_2,
  RANK_GOLD_3,
  RANK_PLATINUM_1,
  RANK_PLATINUM_2,
  RANK_PLATINUM_3,
  RANK_DIAMOND_1,
  RANK_DIAMOND_2,
  RANK_DIAMOND_3,
  RANK_MASTER_1,
  RANK_MASTER_2,
  RANK_MASTER_3,
  RANK_GRANDMASTER,
  RANK_COUNT
} SlippiRank;

enum LastExecutedStatus {
  LAST_EXECUTED_STATUS_NONE,
  LAST_EXECUTED_STATUS_FETCHING,
  LAST_EXECUTED_STATUS_FETCHED,
  LAST_EXECUTED_STATUS_ERROR
};

// STRUCTS
typedef struct RankInfo {
  u8 visibility;
  u8 status;
  SlippiRank rank;
  float ratingOrdinal;
  u8 global;
  u8 regional;
  u32 ratingUpdateCount;
  float ratingChange;
  s8 rankChange;
} RankInfo;

enum RankVisibility {
  VISIBILITY_LOCAL,
  VISIBILITY_OPPONENT
};

Text* text;
int loaderSubtextId;
int ratingChangeSubtextId;
int rankSubtextId;
int ratingSubtextId;
int rankLabelSubtextId;
int lastRatingTextLen;  // Used to offset loader

bool isMenuTransition = true;  // true if we came from the menu. false if we came from in-game
bool allowRankChanges = true;
u8 lastExecutedStatus = LAST_EXECUTED_STATUS_NONE;

const float HIGH_RATING_THRESHOLD = 35.f;
const float MED_RATING_THRESHOLD = 20.f;
const float LOW_RATING_THRESHOLD = 10.f;
const u8 PLACEMENT_THRESHOLD = 5;

// SFX
typedef enum RankSFX : u16 {
  RANK_UP_SMALL = 0xAA,
  RANK_UP_BIG = 0xAB,
  RANK_DOWN_SMALL = 0xBE,
  RANK_DOWN_BIG = 0xBF,
  RATING_INCREASE = 0x69,
  RATING_DECREASE = 0x19E,
  TICK_UP_VOL = 150,
  TICK_DOWN_VOL = 100,
  TICK_UP = 0xBB,
  TICK_DOWN = 0xEA,
} RankSFX;

// ANIMATION
const int RATING_CHANGE_LEN = 140;
const int RANK_CHANGE_LEN = 10;
const int RATING_NOTIFICATION_LEN = 200;
const int NARRATOR_LEN = 140;  // 2 seconds of 'Choose your character!'

// RANK FETCH DURATIONS
const int RETRY_FETCH_0_LEN = 120;
const int RETRY_FETCH_1_LEN = 420;

// GX COLORS
enum GXColors {
  GXCOLOR_WHITE = 0,
  GXCOLOR_GRAY,
  GXCOLOR_RED,
  GXCOLOR_YELLOW,
  GXCOLOR_GREEN,
  GXCOLOR_LIGHT_GRAY,
  GXCOLOR_MAX
};

// FUNCTIONS
void GetRankInfo(ExiSlippi_GetRank_Response* resp);
void FetchRankInfo();
void InitRankInfo();
void SetRankIcon(SlippiRank rank);
void SetRankText(SlippiRank rank, float rating, uint matches_played, RankInfo_FetchStatus status);
void InitRankIcon(SlpCSSDesc* slpCss, SlippiRank rank);
void InitRankInfoText(SlippiRank rank, float rating, uint matches_played, RankInfo_FetchStatus status);
void UpdateRankInfo();
float InterpRating(float ratingOrdinal, float ratingChange);
int GetRatingChangeSFX(float ratingChange);
int GetRankChangeSFX();
void UpdateRankChangeAnim();
void UpdateRatingChange();

#endif // SLIPPI_CSS_RANK_INFO_H
