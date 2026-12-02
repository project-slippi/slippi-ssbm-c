#ifndef SLIPPI_CSS_RANK_INFO_C
#define SLIPPI_CSS_RANK_INFO_C

// TODO: See if unused variables in this file can be removed...
#pragma GCC diagnostic ignored "-Wunused-variable" // there's a few of 'em in here

#include "RankInfo.h"

#include "../../../Files.h"
#include "../../../Game/Sounds.h"
#include "../../../Game/SysText.c"
#include "../../../Slippi.h"

/* static const variables */
static const char* RANK_STRINGS[] = {
    "PENDING",
    "BRONZE 1",
    "BRONZE 2",
    "BRONZE 3",
    "SILVER 1",
    "SILVER 2",
    "SILVER 3",
    "GOLD 1",
    "GOLD 2",
    "GOLD 3",
    "PLATINUM 1",
    "PLATINUM 2",
    "PLATINUM 3",
    "DIAMOND 1",
    "DIAMOND 2",
    "DIAMOND 3",
    "MASTER 1",
    "MASTER 2",
    "MASTER 3",
    "GRANDMASTER",
};
// note: the strings themselves are mutable despite the pointer
//       array itself being immutable. this is due to the same
//       reason as to why QUESTION_MARKS isn't static const (see below)
static char* const WAITING_DOTS[] = { ".", "..", "..." }; 

/* static variables */
static ExiSlippi_GetRank_Response* rankInfoResp;
static JOBJ* rankIconJobj;
static uint ratingUpdateTimer = 0;
static uint ratingChangeLen;  // Rating change sequence length
static uint loaderCount = 0;
static uint loadTimer = 0;

// this would normally be static const but Text_SetText's function signature for
// some reason doesn't have a const qualifier for the string that's passed in
static char QUESTION_MARKS[] = "\x81\x48\x81\x48\x81\x48\x81\x48";  // "????"

static char TEXT_BUFFERS[2][24] = {0}; // reusable text buffers for strings
#define BUFFER     (TEXT_BUFFERS[0])
#define BUFFER_ALT (TEXT_BUFFERS[1])

/**
 * GXColor color array
 *
 * Use the enum definitions provided by GXColors
 * (see: RankInfo.h) to access these by name.
 */
static GXColor COLORS[GXCOLOR_MAX] = {
    {0xff, 0xff, 0xff, 0xff},  // 0: GXCOLOR_WHITE
    {0x8e, 0x91, 0x96, 0xff},  // 1: GXCOLOR_GRAY
    {0xff, 0x00, 0x00, 0xff},  // 2: GXCOLOR_RED
    {0xff, 0xc8, 0x00, 0xff},  // 3: GXCOLOR_YELLOW
    {0x03, 0xfc, 0x1c, 0xff},  // 4: GXCOLOR_GREEN
    {0xaa, 0xad, 0xb2, 0xff}   // 5: GXCOLOR_LIGHT_GRAY
};  // Size: 6 (GXCOLOR_MAX)

void GetRankInfo(ExiSlippi_GetRank_Response* resp) {
  // Get cached rank info from rust
  ExiSlippi_GetRank_Query* q = calloc(sizeof(ExiSlippi_GetRank_Query));
  q->command = ExiSlippi_Command_GET_RANK;
  ExiSlippi_Transfer(q, sizeof(ExiSlippi_GetRank_Query), ExiSlippi_TransferMode_WRITE);
  ExiSlippi_Transfer(resp, sizeof(ExiSlippi_GetRank_Response), ExiSlippi_TransferMode_READ);
  HSD_Free(q);
}

void FetchRankInfo() {
  // OSReport("Fetching rank info...\n");
  // Send dolphin command to pull rank data
  ExiSlippi_FetchRank_Query* q = calloc(sizeof(ExiSlippi_FetchRank_Query));
  q->command = ExiSlippi_Command_FETCH_RANK;
  ExiSlippi_Transfer(q, sizeof(ExiSlippi_FetchRank_Query), ExiSlippi_TransferMode_WRITE);
  HSD_Free(q);
}

void InitRankInfo() {
  // Allocate rank info data
  rankInfoResp = calloc(sizeof(ExiSlippi_GetRank_Response));

  // Load byte from address 0x80479D34. Stores previous minor scene index.
  u8 previousMinor = *(u8*)0x80479D34;
  isMenuTransition = previousMinor == 0;

  // Get rank info before fetching, this is the previous game's state
  GetRankInfo(rankInfoResp);

  bool localRankVisible = rankInfoResp->visibility & (1 << VISIBILITY_LOCAL);
  if (!localRankVisible) {
    // OSReport("rank info disabled %d\n", rankInfoResp->visibility);
    return;
  }

  // Send dolphin command to pull rank data. Only request a fetch when we transition from in-game / game setup.
  // Previous minor version will be 0 only when transitioning from the menus, I think.
  if (!isMenuTransition) {
    FetchRankInfo();
  }

  SlippiCSSDataTable* dt = GetSlpCSSDT();

  // If we are coming from CSS, always show current rank with no animations.
  // We will also allow the rank to change if when we load the CSS initially we are currently fetching or in error
  allowRankChanges = !isMenuTransition || rankInfoResp->status != RankInfo_FetchStatus_FETCHED;

  // If we are coming from in-game, we should show the current rank in the data at the start because we haven't
  // loaded the new rank data yet. We only show prev rank at the start once we've loaded the new data.
  InitRankIcon(dt->SlpCSSDatAddress, rankInfoResp->rank);
  InitRankInfoText(
      rankInfoResp->rank,
      rankInfoResp->ratingOrdinal,
      rankInfoResp->ratingUpdateCount,
      rankInfoResp->status);
}

void SetRankIcon(SlippiRank rank) {
  if (rankIconJobj) {
    // Set rank icon
    JOBJ_ForEachAnim(rankIconJobj, 6, 0x400, AOBJ_ReqAnim, 1, (float)rank);  // HSD_TypeMask::TOBJ 0x400
    JOBJ_AnimAll(rankIconJobj);
    JOBJ_ForEachAnim(rankIconJobj, 6, 0x400, AOBJ_StopAnim, 6, 0, 0);
  }
}

// Returns length of the rating string
void SetRankText(SlippiRank rank, float rating, uint matches_played, RankInfo_FetchStatus status) {
  sprintf(BUFFER, RANK_STRINGS[rank]);

  Text_SetText(text, rankSubtextId, BUFFER);
  Text_SetColor(text, rankSubtextId, &COLORS[GXCOLOR_WHITE]);

  // OSReport("Rank / rating text being set. Status: %d\n", status);

  // If fetching and we have no rank yet, show question marks
  // This will show them both while we are in pending or if a fetch failed. That's fine
  bool isFetching = status == RankInfo_FetchStatus_FETCHING;
  if (isFetching && rank == 0) {
    // Gray out rating text if elo is pending
    Text_SetText(text, ratingSubtextId, QUESTION_MARKS);  // Show question mark if match data is unreported
    Text_SetColor(text, ratingSubtextId, &COLORS[GXCOLOR_GRAY]);

    // Indicate the string is longer because the question marks are wide
    lastRatingTextLen = 6;
    return;
  }

  // Check if the user has completed their placement matches
  bool isPlaced = matches_played >= PLACEMENT_THRESHOLD;
  // Check if the user has completed their placement matches
  if (isPlaced) {
    // Show rating if placed
    sprintf(BUFFER, "%0.1f", rating);
  } else {
    // Show remaining number of sets if not placed
    sprintf(BUFFER, "%d SETS REQUIRED", 5 - matches_played);
  }

  Text_SetText(text, ratingSubtextId, BUFFER);
  Text_SetColor(text, ratingSubtextId, &COLORS[GXCOLOR_LIGHT_GRAY]);

  lastRatingTextLen = strlen(BUFFER);
}

void InitRankIcon(SlpCSSDesc* slpCss, SlippiRank rank) {
  GOBJ* gobj = GObj_Create(0x4, 0x5, 0x80);
  rankIconJobj = JOBJ_LoadJoint(slpCss->rankIcons->jobj);

  rankIconJobj->trans.X = -9.f;
  rankIconJobj->trans.Y = -12.5f;
  rankIconJobj->scale.X = 2.f;
  rankIconJobj->scale.Y = 2.f;
  JOBJ_SetMtxDirtySub(rankIconJobj);

  // Get all animations
  JOBJ_AddSetAnim(rankIconJobj, slpCss->rankIcons, 0);
  JOBJ_ReqAnimAll(rankIconJobj, 0.0);

  SetRankIcon(rank);

  // Initialize bob animation
  JOBJ_ForEachAnim(rankIconJobj, 6, 0x20, AOBJ_ReqAnim, 1, 0.f);  // HSD_TypeMask::JOBJ 0x20
  JOBJ_AnimAll(rankIconJobj);
  JOBJ_ForEachAnim(rankIconJobj, 6, 0x20, AOBJ_StopAnim, 6, 0, 0);

  GObj_AddObject(gobj, 0x4, rankIconJobj);
  GObj_AddGXLink(gobj, GXLink_Common, 1, 129);
}

void InitRankInfoText(SlippiRank rank, float rating, uint matches_played, RankInfo_FetchStatus status) {
  // Create text object for rank info
  text = Text_CreateText(0, 0);
  text->kerning = 1;
  text->align = 0;
  text->use_aspect = 1;
  text->scale = (Vec2){0.01, 0.01};
  text->aspect.X *= 2.5;

  // Create rank label text
  rankLabelSubtextId = Text_AddSubtext(text, -1110, 850, "Rank");
  Text_SetScale(text, rankLabelSubtextId, 4, 4);
  Text_SetColor(text, rankLabelSubtextId, &COLORS[GXCOLOR_GRAY]);

  // Create rank text
  rankSubtextId = Text_AddSubtext(text, -640, 1100, "");
  Text_SetScale(text, rankSubtextId, 4, 4);
  // Create rating text
  ratingSubtextId = Text_AddSubtext(text, -640, 1250, "");
  Text_SetScale(text, ratingSubtextId, 3.5, 3.5);
  // Set text
  SetRankText(rank, rating, matches_played, status);

  // Initialize rank loader
  loaderSubtextId = Text_AddSubtext(text, -640, 1224, "");
  Text_SetScale(text, loaderSubtextId, 4.25, 4.25);
  Text_SetColor(text, loaderSubtextId, &COLORS[GXCOLOR_YELLOW]);
}

void UpdateRankInfo() {
  bool enabled = rankInfoResp->visibility & (1 << VISIBILITY_LOCAL);
  if (!enabled) {
    return;
  }

  // See where this is set for more info about when this happens.
  if (!allowRankChanges) {
    return;
  }

  // Make sure the rank info is up to date
  GetRankInfo(rankInfoResp);

  u8 responseStatus = rankInfoResp->status;
  s8 rank = rankInfoResp->rank; /* unused */

  if (responseStatus == RankInfo_FetchStatus_FETCHED) {
    // bool error = rankInfoResp->status == RankInfo_ResponseStatus_ERROR;
    bool hasChanged = rankInfoResp->ratingChange != 0 || rankInfoResp->rankChange != 0; /* unused */
    bool isPlaced = rankInfoResp->ratingUpdateCount >= PLACEMENT_THRESHOLD;

    // Only initialize the fetched status if we didn't previously process a fetched response status
    if (lastExecutedStatus != LAST_EXECUTED_STATUS_FETCHED) {
      // Determine the duration of the rating increase / decrease
      float change = rankInfoResp->ratingChange;
      if (abs(change) < LOW_RATING_THRESHOLD) {
        ratingChangeLen = RATING_CHANGE_LEN * 0.25f;
      } else if (abs(change) < MED_RATING_THRESHOLD) {
        ratingChangeLen = RATING_CHANGE_LEN * 0.5f;
      } else {
        ratingChangeLen = RATING_CHANGE_LEN;
      }

      SlippiCSSDataTable* dt = GetSlpCSSDT(); /* unused */
      // Here we load the "previous" values because we are about to transition from those to the current.
      uint matchesPlayed = rankInfoResp->ratingUpdateCount;
      u8 prevRank = rankInfoResp->rank - rankInfoResp->rankChange;
      float prevRating = rankInfoResp->ratingOrdinal - rankInfoResp->ratingChange;
      SetRankIcon(prevRank);
      SetRankText(prevRank, prevRating, matchesPlayed, responseStatus);

      // Clear loader
      Text_SetText(text, loaderSubtextId, "");
    } else if (isPlaced) {
      UpdateRatingChange();
      int rankChange = rankInfoResp->rankChange;
      if (rankChange != 0) {
        UpdateRankChangeAnim();
      }
    }

    // Allow other states to be initialized again
    lastExecutedStatus = LAST_EXECUTED_STATUS_FETCHED;
  } else if (responseStatus == RankInfo_FetchStatus_ERROR) {
    // Initialize error state
    if (lastExecutedStatus != LAST_EXECUTED_STATUS_ERROR) {
      // Clear loader
      Text_SetText(text, loaderSubtextId, "");

      sprintf(BUFFER, "Error");
      sprintf(BUFFER_ALT, "Failed to get rank");

      Text_SetText(text, rankSubtextId, BUFFER);
      Text_SetColor(text, rankSubtextId, &COLORS[GXCOLOR_WHITE]);

      Text_SetText(text, ratingSubtextId, BUFFER_ALT);
      Text_SetColor(text, ratingSubtextId, &COLORS[GXCOLOR_RED]);
    }

    // Prevent error logic from looping, allow rank initialization again
    lastExecutedStatus = LAST_EXECUTED_STATUS_ERROR;
  } else if (rankInfoResp->status == RankInfo_FetchStatus_FETCHING) {
    // Initialize fetching state
    if (lastExecutedStatus != LAST_EXECUTED_STATUS_FETCHING) {
      // Set the rank icon and text values based on what data we previously had. That means loading
      // the "current" values because we haven't loaded the new stuff yet.
      uint matchesPlayed = rankInfoResp->ratingUpdateCount;
      SetRankIcon(rankInfoResp->rank);
      SetRankText(rankInfoResp->rank, rankInfoResp->ratingOrdinal, matchesPlayed, responseStatus);

      // Set loader position
      float loaderPosX = -640.f + (lastRatingTextLen * 60.f);
      Text_SetPosition(text, loaderSubtextId, loaderPosX, 1224);
    }

    // Update unreported loader
    if (loadTimer % 15 == 0) {
      Text_SetText(text, loaderSubtextId, WAITING_DOTS[loaderCount]);
      loaderCount++;
      loaderCount = loaderCount % 3;
    }

    loadTimer++;

    // Reset rank initialization and error shown flags
    lastExecutedStatus = LAST_EXECUTED_STATUS_FETCHING;
  }
}

float InterpRating(float ratingOrdinal, float ratingChange) {
  // Percent completion of rating increment
  float completion = ratingUpdateTimer / (float)ratingChangeLen;
  return (ratingOrdinal - ratingChange) + (ratingChange * completion);
}

int GetRatingChangeSFX(float ratingChange /* unused */) {
  if (rankInfoResp->ratingChange > 0) {
    return TICK_UP;
  }
  if (rankInfoResp->ratingChange < 0) {
    return TICK_DOWN;
  } else {
    return 0xD0;
  }
}

int GetRankChangeSFX() {
  if (rankInfoResp->rankChange > 0) {
    return RANK_UP_SMALL;
  } else if (rankInfoResp->rankChange < 0) {
    return RANK_DOWN_SMALL;
  } else {
    return 0xD0;
  }
}

void UpdateRankChangeAnim() {
  if (ratingUpdateTimer >= ratingChangeLen) {
    const int rankAnimFrame = ratingUpdateTimer - ratingChangeLen;
    if (rankAnimFrame > 0 && rankAnimFrame < RANK_CHANGE_LEN) {
      JOBJ_ForEachAnim(rankIconJobj, 6, 0x20, AOBJ_ReqAnim, 1, (float)rankAnimFrame);  // HSD_TypeMask::JOBJ 0x20
      JOBJ_AnimAll(rankIconJobj);
    }
  }
}

void UpdateRatingChange() {
  // Increment rating ordinal text
  if (ratingUpdateTimer % 2 == 1 && ratingUpdateTimer < ratingChangeLen) {
    // Calculate rating increment for counting effect
    float displayRating = InterpRating(
        rankInfoResp->ratingOrdinal,
        rankInfoResp->ratingChange);

    sprintf(BUFFER, "%0.1f", displayRating);
    Text_SetText(text, ratingSubtextId, BUFFER);

    u8 tickVolume = 0;
    if (rankInfoResp->ratingChange > 0) {
      tickVolume = TICK_UP_VOL;
    }
    if (rankInfoResp->ratingChange < 0) {
      tickVolume = TICK_DOWN_VOL;
    }

    // Play tick sound effect during rating change
    SFX_PlayRaw(GetRatingChangeSFX(rankInfoResp->ratingChange), tickVolume, 64, 0, 0);
  } else if (ratingUpdateTimer == ratingChangeLen) {
    // Set rating text to exact amount to prevent interp inaccuracies
    sprintf(BUFFER, "%0.1f", rankInfoResp->ratingOrdinal);
    Text_SetText(text, ratingSubtextId, BUFFER);
  }

  if (ratingUpdateTimer == ratingChangeLen + RANK_CHANGE_LEN) {
    // Play sound for rank up / down
    SFX_PlayRaw(GetRankChangeSFX(), 255, 64, 0, 0);
  }

  if (ratingUpdateTimer < ratingChangeLen + RANK_CHANGE_LEN + RATING_NOTIFICATION_LEN) {
    if (ratingUpdateTimer == ratingChangeLen + (int)(RANK_CHANGE_LEN / 2) + 1) {
      // Handle rank-up SFX and show rating change notification
      if (rankInfoResp->ratingChange != 0) {
        sprintf(BUFFER, "%s%0.1f", (rankInfoResp->ratingChange > 0 ? "\x81\x7B" : "\x81\x7C"), fabs(rankInfoResp->ratingChange));

        // Create subtext for rating change
        ratingChangeSubtextId = Text_AddSubtext(text, -225, 1260, BUFFER);
        Text_SetScale(text, ratingChangeSubtextId, 3.0, 3.0);

        // Determine text color
        if (rankInfoResp->ratingChange > 0) {
          Text_SetColor(text, ratingChangeSubtextId, &COLORS[GXCOLOR_GREEN]);
          // Play sfx for end of counting
          SFX_PlayRaw(RATING_INCREASE, 255, 64, 0, 0);
        }
        if (rankInfoResp->ratingChange < 0) {
          Text_SetColor(text, ratingChangeSubtextId, &COLORS[GXCOLOR_RED]);
          // Play sfx for end of counting
          SFX_PlayRaw(RATING_DECREASE, 255, 64, 0, 0);
        }
      } else {
        // In the case where there is no rating change, assume the result did not go through
        ratingChangeSubtextId = Text_AddSubtext(text, -225, 1260, "result pending");
        Text_SetScale(text, ratingChangeSubtextId, 3.0, 3.0);
        Text_SetColor(text, ratingChangeSubtextId, &COLORS[GXCOLOR_YELLOW]);
      }

      // Set new rank icon and text
      if (rankInfoResp->rankChange != 0) {
        // Update rank icon
        u8 newRank = rankInfoResp->rank;
        SetRankIcon(newRank);
        // Update rank text
        float newRating = rankInfoResp->ratingOrdinal;
        uint matchesPlayed = rankInfoResp->ratingUpdateCount;
        SetRankText(newRank, newRating, matchesPlayed, RankInfo_FetchStatus_FETCHED);
      }
    }

    // Clear notification string after rating change
    if (ratingUpdateTimer == ratingChangeLen + RANK_CHANGE_LEN + RATING_NOTIFICATION_LEN - 1) {
      if (ratingChangeSubtextId != 0) {
        Text_SetText(text, ratingChangeSubtextId, "");
      }
    }
  }
  ratingUpdateTimer++;
}

#endif  // SLIPPI_CSS_RANK_INFO_C
