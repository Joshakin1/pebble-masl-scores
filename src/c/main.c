// MASL Scores - watch app
// Shows a scrollable list of MASL games and the division standings. Select
// switches between the two screens; a long press of Select refreshes. On
// touchscreen watches, swiping scrolls and tapping acts like Select.

#include <pebble.h>

// Demo mode for store screenshots: made-up games and standings, phone messages
// ignored, and a tap (shake) cycles through the scenes in demo_scene().
// tools/screenshots.sh turns it on with MASL_DEMO=1; in CloudPebble, uncomment
// this line instead. Never release a demo build.
// #define MASL_DEMO

#define MAX_GAMES 30
#define MAX_STANDINGS 16
#define TEAM_LEN 20
#define SCORE_LEN 4
#define STAT_LEN 5
#define SUBTITLE_LEN 40

#define NUM_STAT_COLUMNS 4
// Height of a single title/status row shown before data arrives.
#define EMPTY_ROW_HEIGHT 44
#define LOGO_W 24
#define LOGO_H 20
// Logos are color only; at this size they don't survive black and white.
#define LOGO_SPACE PBL_IF_COLOR_ELSE(LOGO_W + 4, 0)
#define MARGIN PBL_IF_ROUND_ELSE(20, 4)

// Selected-row color, set from the phone's settings page (0xRRGGBB).
#define PERSIST_KEY_HIGHLIGHT 1
#define DEFAULT_HIGHLIGHT 0x55AAFF  // GColorPictonBlue
// Text size, set from the settings page: 0 = default, 1 = larger, 2 = jumbo.
#define PERSIST_KEY_TEXT_SIZE 2
#define NUM_TEXT_SIZES 3
// What Back does on the second screen, set from the settings page.
#define PERSIST_KEY_BACK_MODE 3
#define BACK_EXITS 0     // Select swaps the screens, so Back always exits
#define BACK_PREVIOUS 1  // Select stacks the screens, so Back returns to the last one
// What happens to a team name too long for its line, set from the settings page.
#define PERSIST_KEY_LONG_NAMES 4
#define LONG_NAMES_SHRINK 0      // drop the logo, then use the next smaller font
#define LONG_NAMES_ABBREVIATE 1  // keep the logo and show the 3-letter abbreviation
#define LONG_NAMES_CUT 2         // drop the logo, then cut off with an ellipsis

typedef struct {
  char away[TEAM_LEN];
  char away_score[SCORE_LEN];
  char home[TEAM_LEN];
  char home_score[SCORE_LEN];
  char subtitle[SUBTITLE_LEN];
} Game;

typedef struct {
  char rank[STAT_LEN];
  char team[TEAM_LEN];
  char games_played[STAT_LEN];
  char wins[STAT_LEN];
  char losses[STAT_LEN];
  char ot_losses[STAT_LEN];
  char points[STAT_LEN];
  char reg_wins[STAT_LEN];
  char diff[STAT_LEN];
} Standing;

typedef struct {
  const char *label;
  int width;
  GTextAlignment align;
} StatColumn;

// Fonts and sizes for one text size. Gothic glyphs sit a few pixels below the
// top of their box, so text boxes are shifted up by the *_dy offsets.
typedef struct {
  const char *team_font;    // team names, ranks and points
  const char *score_font;   // game scores
  const char *status_font;  // date/status line and standings stats
  const char *header_font;  // standings key and "Tiebreakers"
  int status_line_h;        // one line of the status font
  int line_h;               // one team line
  int text_dy;              // team font offset within a line
  int logo_dy;              // logo offset within a line
  int score_w;
  int score_dy;             // score font offset within a line
  int score_h;
  int row_h;                // shortest game row: away line, home line, then
                            // date/status (taller when the status wraps)
  int standings_row_h;      // rank, logo, team and points, then stats underneath
  int tiebreak_row_h;       // "Tiebreakers" title plus the order, wrapping
  int tiebreak_text_y;      // where the order starts under the title
  int header_h;             // standings key
  int rank_w;
  int pts_w;
  // Games played and record, then the main tiebreakers after points in order
  // (head-to-head is skipped). Columns that don't fit the screen width are
  // dropped from the end. W-L-OT gets the most room so its bold label isn't
  // cut off.
  StatColumn cols[NUM_STAT_COLUMNS];
} Layout;

static const Layout s_layouts[NUM_TEXT_SIZES] = {
  // Default. All four stat columns fit on a 144px screen (114 of 116px).
  {
    .team_font = FONT_KEY_GOTHIC_18_BOLD,
    .score_font = FONT_KEY_GOTHIC_24_BOLD,
    .status_font = FONT_KEY_GOTHIC_14,
    .header_font = FONT_KEY_GOTHIC_14_BOLD,
    .status_line_h = 16,
    .line_h = 22, .text_dy = -3, .logo_dy = 1,
    // Gothic 24's digits start about 8px into their box.
    .score_w = 30, .score_dy = -7, .score_h = 28,
    .row_h = 62, .standings_row_h = 36,
    .tiebreak_row_h = 48, .tiebreak_text_y = 12,
    .header_h = MENU_CELL_BASIC_HEADER_HEIGHT,
    .rank_w = 16, .pts_w = 26,
    .cols = {
      { "GP", 18, GTextAlignmentLeft },
      { "W-L-OT", 52, GTextAlignmentCenter },
      { "RW", 20, GTextAlignmentRight },
      { "GD", 24, GTextAlignmentRight },
    },
  },
  // Larger. On 144px screens GD doesn't fit and is dropped.
  {
    .team_font = FONT_KEY_GOTHIC_24_BOLD,
    .score_font = FONT_KEY_GOTHIC_28_BOLD,
    .status_font = FONT_KEY_GOTHIC_18,
    .header_font = FONT_KEY_GOTHIC_18_BOLD,
    .status_line_h = 20,
    .line_h = 28, .text_dy = -6, .logo_dy = 3,
    .score_w = 36, .score_dy = -9, .score_h = 36,
    .row_h = 78, .standings_row_h = 50,
    .tiebreak_row_h = 64, .tiebreak_text_y = 18,
    .header_h = 22,
    .rank_w = 20, .pts_w = 32,
    .cols = {
      { "GP", 22, GTextAlignmentLeft },
      { "W-L-OT", 60, GTextAlignmentCenter },
      { "RW", 24, GTextAlignmentRight },
      { "GD", 28, GTextAlignmentRight },
    },
  },
  // Jumbo. Bold status text; on 144px screens GD is dropped, longer team
  // names lose their logo, and in the standings Ambush, Sockers and Strykers
  // (73-80px in Gothic 28 Bold, 70px of room) don't fit even without it.
  // Three-letter abbreviations (37px at most) fit beside the logo (42px);
  // UCFC (46px) doesn't.
  {
    .team_font = FONT_KEY_GOTHIC_28_BOLD,
    .score_font = FONT_KEY_BITHAM_30_BLACK,
    .status_font = FONT_KEY_GOTHIC_18_BOLD,
    .header_font = FONT_KEY_GOTHIC_18_BOLD,
    .status_line_h = 20,
    .line_h = 32, .text_dy = -8, .logo_dy = 6,
    .score_w = 44, .score_dy = -8, .score_h = 40,
    .row_h = 88, .standings_row_h = 54,
    .tiebreak_row_h = 64, .tiebreak_text_y = 18,
    .header_h = 22,
    .rank_w = 22, .pts_w = 40,
    .cols = {
      { "GP", 22, GTextAlignmentLeft },
      { "W-L-OT", 62, GTextAlignmentCenter },
      { "RW", 24, GTextAlignmentRight },
      { "GD", 28, GTextAlignmentRight },
    },
  },
};

#if defined(PBL_COLOR)
typedef struct {
  const char *name;  // short team name as it appears in the ticker
  uint32_t resource_id;
  GBitmap *bitmap;
} TeamLogo;

static TeamLogo s_logos[] = {
  { "Ambush", RESOURCE_ID_LOGO_AMBUSH, NULL },
  { "Blast", RESOURCE_ID_LOGO_BLAST, NULL },
  { "Comets", RESOURCE_ID_LOGO_COMETS, NULL },
  { "Sockers", RESOURCE_ID_LOGO_SOCKERS, NULL },
  { "Spirits", RESOURCE_ID_LOGO_SPIRITS, NULL },
  { "Stars", RESOURCE_ID_LOGO_STARS, NULL },
  { "Strykers", RESOURCE_ID_LOGO_STRYKERS, NULL },
  { "UCFC", RESOURCE_ID_LOGO_UCFC, NULL },
  { "Wave", RESOURCE_ID_LOGO_WAVE, NULL },
};
#define NUM_LOGOS ARRAY_LENGTH(s_logos)

static GColor s_highlight_bg;
static GColor s_highlight_fg;
#endif

// City abbreviations for names that don't fit. The feed has none, so these
// are our own; a team not listed uses the first three letters of its name.
typedef struct {
  const char *name;
  const char *abbr;
} TeamAbbr;

static const TeamAbbr s_abbrs[] = {
  { "Ambush", "STL" },    // St. Louis
  { "Blast", "BAL" },     // Baltimore
  { "Comets", "KCC" },    // Kansas City
  { "Sockers", "SDS" },   // San Diego
  { "Spirits", "LVS" },   // Lehigh Valley
  { "Stars", "TAC" },     // Tacoma
  { "Strykers", "EMP" },  // Empire
  { "UCFC", "UCFC" },     // Utica City FC
  { "Wave", "MKE" },      // Milwaukee
};

// With BACK_EXITS only one of the two windows is on the stack at a time
// (Select swaps them), so Back always exits the app. With BACK_PREVIOUS Select
// pushes the other window on top, so Back returns to the screen before it.
// Each menu is NULL while its window is closed.
static int s_back_mode = BACK_EXITS;
static int s_long_names = LONG_NAMES_SHRINK;
static Window *s_window;
static MenuLayer *s_menu_layer;
static MenuIndex s_games_selection;  // restored when the schedule reopens
static Window *s_standings_window;
static MenuLayer *s_standings_menu;
static int s_text_size = 0;
static const Layout *s_layout = &s_layouts[0];
static GFont s_team_font;
static GFont s_small_team_font;  // the next size down, for names that don't fit
static GFont s_status_font;
static GFont s_header_font;
static GFont s_score_font;
static Game s_games[MAX_GAMES];
static int s_game_count = 0;
static char s_status[48] = "Loading...";
static Standing s_standings[MAX_STANDINGS];
static int s_standing_count = 0;
static char s_standings_status[48] = "Loading...";

// ---------- Logos ----------

static void load_logos(void) {
#if defined(PBL_COLOR)
  for (size_t i = 0; i < NUM_LOGOS; i++) {
    s_logos[i].bitmap = gbitmap_create_with_resource(s_logos[i].resource_id);
  }
#endif
}

static void unload_logos(void) {
#if defined(PBL_COLOR)
  for (size_t i = 0; i < NUM_LOGOS; i++) {
    gbitmap_destroy(s_logos[i].bitmap);
    s_logos[i].bitmap = NULL;
  }
#endif
}

// Returns NULL for unknown teams and on black-and-white watches.
static GBitmap *find_logo(const char *team) {
#if defined(PBL_COLOR)
  for (size_t i = 0; i < NUM_LOGOS; i++) {
    if (strcmp(s_logos[i].name, team) == 0) return s_logos[i].bitmap;
  }
#endif
  return NULL;
}

static void draw_logo(GContext *ctx, const char *team, int x, int y) {
  GBitmap *logo = find_logo(team);
  if (logo) {
    graphics_context_set_compositing_mode(ctx, GCompOpSet);
    graphics_draw_bitmap_in_rect(ctx, logo, GRect(x, y, LOGO_W, LOGO_H));
  }
}

// The team's abbreviation, valid until the next call.
static const char *team_abbr(const char *team) {
  for (size_t i = 0; i < ARRAY_LENGTH(s_abbrs); i++) {
    if (strcmp(s_abbrs[i].name, team) == 0) return s_abbrs[i].abbr;
  }
  static char fallback[4];
  size_t i = 0;
  for (; i < 3 && team[i]; i++) {
    char c = team[i];
    fallback[i] = (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
  }
  fallback[i] = '\0';
  return fallback;
}

static int text_width(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(
      text, font, GRect(0, 0, 1000, 100), GTextOverflowModeFill, GTextAlignmentLeft).w;
}

// [logo] Name in a line w wide starting at (x, y), in the team font of the
// current text size. What happens to a name that wouldn't fit beside its logo
// depends on the long-names setting: abbreviate it and keep the logo, or drop
// the logo and then, if it still doesn't fit, either use the next smaller
// font (centered in the line) or cut it off. This only happens with bigger
// text on narrow screens (e.g. Jumbo standings on a 144px screen).
static void draw_team_name(GContext *ctx, const char *team, int x, int y, int w) {
  const Layout *l = s_layout;
  GFont font = s_team_font;
  int text_dy = l->text_dy;
  int logo_space = LOGO_SPACE;
  const char *text = team;  // the name, or its abbreviation
  int name_w = text_width(text, font);
  if (name_w > w - logo_space) {
    if (s_long_names == LONG_NAMES_ABBREVIATE) {
      text = team_abbr(team);
      name_w = text_width(text, font);
      // UCFC is four letters and too wide for the Jumbo standings on a 144px
      // screen, so it shows there without its logo.
      if (name_w > w - logo_space) logo_space = 0;
    } else {
      logo_space = 0;
    }
  }
  if (name_w > w && s_long_names == LONG_NAMES_SHRINK && s_text_size > 0) {
    const Layout *small = &s_layouts[s_text_size - 1];
    font = s_small_team_font;
    text_dy = small->text_dy + (l->line_h - small->line_h) / 2;
    logo_space = (text_width(text, font) <= w - LOGO_SPACE) ? LOGO_SPACE : 0;
  }
  if (logo_space) draw_logo(ctx, team, x, y + l->logo_dy);
  graphics_draw_text(ctx, text, font, GRect(x + logo_space, y + text_dy, w - logo_space, l->line_h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
}

// ---------- Highlight color ----------

static void style_menu(MenuLayer *menu) {
#if defined(PBL_COLOR)
  if (!menu) return;
  menu_layer_set_highlight_colors(menu, s_highlight_bg, s_highlight_fg);
  layer_mark_dirty(menu_layer_get_layer(menu));
#endif
}

static void set_highlight(int32_t hex) {
#if defined(PBL_COLOR)
  s_highlight_bg = GColorFromHEX(hex);
  // Black text on light colors, white on dark (each channel is 0-3).
  int brightness = 299 * s_highlight_bg.r + 587 * s_highlight_bg.g + 114 * s_highlight_bg.b;
  s_highlight_fg = (brightness > 1500) ? GColorBlack : GColorWhite;
  style_menu(s_menu_layer);
  style_menu(s_standings_menu);
#endif
}

static int32_t load_highlight(void) {
  return persist_exists(PERSIST_KEY_HIGHLIGHT)
      ? persist_read_int(PERSIST_KEY_HIGHLIGHT) : DEFAULT_HIGHLIGHT;
}

// ---------- Text size ----------

static void set_text_size(int size) {
  if (size < 0 || size >= NUM_TEXT_SIZES) size = 0;
  s_text_size = size;
  s_layout = &s_layouts[size];
  s_team_font = fonts_get_system_font(s_layout->team_font);
  s_small_team_font = fonts_get_system_font(s_layouts[size > 0 ? size - 1 : 0].team_font);
  s_score_font = fonts_get_system_font(s_layout->score_font);
  s_status_font = fonts_get_system_font(s_layout->status_font);
  s_header_font = fonts_get_system_font(s_layout->header_font);
}

static int load_text_size(void) {
  return persist_exists(PERSIST_KEY_TEXT_SIZE) ? persist_read_int(PERSIST_KEY_TEXT_SIZE) : 0;
}

// ---------- Back button ----------

static void set_back_mode(int mode) {
  s_back_mode = (mode == BACK_PREVIOUS) ? BACK_PREVIOUS : BACK_EXITS;
}

static int load_back_mode(void) {
  return persist_exists(PERSIST_KEY_BACK_MODE) ? persist_read_int(PERSIST_KEY_BACK_MODE) : BACK_EXITS;
}

// ---------- Long team names ----------

static void set_long_names(int mode) {
  s_long_names = (mode >= LONG_NAMES_SHRINK && mode <= LONG_NAMES_CUT) ? mode : LONG_NAMES_SHRINK;
}

static int load_long_names(void) {
  return persist_exists(PERSIST_KEY_LONG_NAMES)
      ? persist_read_int(PERSIST_KEY_LONG_NAMES) : LONG_NAMES_SHRINK;
}

// ---------- Messaging ----------

static void request_refresh(void) {
#ifdef MASL_DEMO
  return;
#endif
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_uint8(iter, MESSAGE_KEY_Refresh, 1);
    app_message_outbox_send();
    snprintf(s_status, sizeof(s_status), "Refreshing...");
    if (s_game_count == 0 && s_menu_layer) menu_layer_reload_data(s_menu_layer);
  }
}

static void request_standings(void) {
#ifdef MASL_DEMO
  return;
#endif
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_uint8(iter, MESSAGE_KEY_GetStandings, 1);
    app_message_outbox_send();
    snprintf(s_standings_status, sizeof(s_standings_status), "Loading...");
    if (s_standing_count == 0 && s_standings_menu) menu_layer_reload_data(s_standings_menu);
  }
}

// Copy up to (max - 1) chars of src[start..end) into dest.
static void copy_field(char *dest, size_t max, const char *start, const char *end) {
  size_t len = (size_t)(end - start);
  if (len >= max) len = max - 1;
  memcpy(dest, start, len);
  dest[len] = '\0';
}

// Copy the field starting at p (up to the next '|' or end) into dest and
// return the start of the following field.
static const char *next_field(const char *p, const char *end, char *dest, size_t max) {
  const char *sep = p;
  while (sep < end && *sep != '|') sep++;
  copy_field(dest, max, p, sep);
  return (sep < end) ? sep + 1 : end;
}

// Payload format, one game per line: "away|awayScore|home|homeScore|subtitle"
static void parse_games(const char *payload) {
  s_game_count = 0;
  const char *line = payload;
  while (*line && s_game_count < MAX_GAMES) {
    const char *line_end = strchr(line, '\n');
    if (!line_end) line_end = line + strlen(line);

    Game *g = &s_games[s_game_count];
    const char *p = line;
    p = next_field(p, line_end, g->away, TEAM_LEN);
    p = next_field(p, line_end, g->away_score, SCORE_LEN);
    p = next_field(p, line_end, g->home, TEAM_LEN);
    p = next_field(p, line_end, g->home_score, SCORE_LEN);
    next_field(p, line_end, g->subtitle, SUBTITLE_LEN);
    s_game_count++;

    line = (*line_end) ? line_end + 1 : line_end;
  }
}

// Payload format, one team per line: "rank|team|gp|w|l|ot|pts|rw|diff"
static void parse_standings(const char *payload) {
  s_standing_count = 0;
  const char *line = payload;
  while (*line && s_standing_count < MAX_STANDINGS) {
    const char *line_end = strchr(line, '\n');
    if (!line_end) line_end = line + strlen(line);

    Standing *s = &s_standings[s_standing_count];
    const char *p = line;
    p = next_field(p, line_end, s->rank, STAT_LEN);
    p = next_field(p, line_end, s->team, TEAM_LEN);
    p = next_field(p, line_end, s->games_played, STAT_LEN);
    p = next_field(p, line_end, s->wins, STAT_LEN);
    p = next_field(p, line_end, s->losses, STAT_LEN);
    p = next_field(p, line_end, s->ot_losses, STAT_LEN);
    p = next_field(p, line_end, s->points, STAT_LEN);
    p = next_field(p, line_end, s->reg_wins, STAT_LEN);
    next_field(p, line_end, s->diff, STAT_LEN);
    s_standing_count++;

    line = (*line_end) ? line_end + 1 : line_end;
  }
}

static void inbox_received(DictionaryIterator *iter, void *context) {
#ifdef MASL_DEMO
  return;  // keep the demo data and settings
#endif
  Tuple *games = dict_find(iter, MESSAGE_KEY_Games);
  if (games) {
    parse_games(games->value->cstring);
    s_status[0] = '\0';
  }
  Tuple *status = dict_find(iter, MESSAGE_KEY_Status);
  if (status) {
    snprintf(s_status, sizeof(s_status), "%s", status->value->cstring);
  }
  Tuple *standings = dict_find(iter, MESSAGE_KEY_Standings);
  if (standings) {
    parse_standings(standings->value->cstring);
    s_standings_status[0] = '\0';
  }
  Tuple *standings_status = dict_find(iter, MESSAGE_KEY_StandingsStatus);
  if (standings_status) {
    snprintf(s_standings_status, sizeof(s_standings_status), "%s",
             standings_status->value->cstring);
  }
  Tuple *highlight = dict_find(iter, MESSAGE_KEY_HighlightColor);
  if (highlight) {
    persist_write_int(PERSIST_KEY_HIGHLIGHT, highlight->value->int32);
    set_highlight(highlight->value->int32);
  }
  Tuple *text_size = dict_find(iter, MESSAGE_KEY_TextSize);
  if (text_size) {
    persist_write_int(PERSIST_KEY_TEXT_SIZE, text_size->value->int32);
    set_text_size(text_size->value->int32);
  }
  Tuple *back_mode = dict_find(iter, MESSAGE_KEY_BackButton);
  if (back_mode) {
    persist_write_int(PERSIST_KEY_BACK_MODE, back_mode->value->int32);
    set_back_mode(back_mode->value->int32);
  }
  Tuple *long_names = dict_find(iter, MESSAGE_KEY_LongNames);
  if (long_names) {
    persist_write_int(PERSIST_KEY_LONG_NAMES, long_names->value->int32);
    set_long_names(long_names->value->int32);
  }
  if (s_menu_layer) menu_layer_reload_data(s_menu_layer);
  if (s_standings_menu) menu_layer_reload_data(s_standings_menu);

  // The phone picks today's game when the app opens or the settings change.
  Tuple *start = dict_find(iter, MESSAGE_KEY_StartGame);
  if (start && games && start->value->int32 >= 0 && start->value->int32 < s_game_count) {
    s_games_selection = (MenuIndex) { .section = 0, .row = (uint16_t)start->value->int32 };
    if (s_menu_layer) {
      menu_layer_set_selected_index(s_menu_layer, s_games_selection, MenuRowAlignCenter, false);
    }
  }
}

static void inbox_dropped(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "Message dropped: %d", (int)reason);
}

// ---------- Standings window ----------

// After the teams, one more row lists the full MASL tiebreak order.
static uint16_t standings_num_rows(MenuLayer *menu, uint16_t section, void *context) {
  return s_standing_count > 0 ? s_standing_count + 1 : 1;
}

static int16_t standings_cell_height(MenuLayer *menu, MenuIndex *index, void *context) {
  if (s_standing_count == 0) return EMPTY_ROW_HEIGHT;
  return index->row < s_standing_count ? s_layout->standings_row_h : s_layout->tiebreak_row_h;
}

static int16_t standings_header_height(MenuLayer *menu, uint16_t section, void *context) {
  return s_layout->header_h;
}

// The stat columns under each team, within width w. The header draws its
// labels with the same function so the key lines up with the numbers.
static void draw_stat_columns(GContext *ctx, GFont font, int x, int y, int w, int h,
                              const char *values[NUM_STAT_COLUMNS]) {
  int col_x = x;
  const StatColumn *cols = s_layout->cols;
  for (int i = 0; i < NUM_STAT_COLUMNS; i++) {
    int col_w = cols[i].width;
    if (col_x + col_w > x + w) break;
    graphics_draw_text(ctx, values[i], font, GRect(col_x, y, col_w, h),
                       GTextOverflowModeTrailingEllipsis, cols[i].align, NULL);
    col_x += col_w;
  }
}

static void standings_draw_header(GContext *ctx, const Layer *cell, uint16_t section, void *context) {
  GRect bounds = layer_get_bounds(cell);
  int x = MARGIN;
  int w = bounds.size.w - 2 * MARGIN;
  int stats_x = x + s_layout->rank_w + 4;
  // Keys the stat columns on each row's second line. Points (right side of the
  // first line) aren't labeled.
  const char *labels[NUM_STAT_COLUMNS];
  for (int i = 0; i < NUM_STAT_COLUMNS; i++) labels[i] = s_layout->cols[i].label;
  draw_stat_columns(ctx, s_header_font, stats_x, -2, w - (stats_x - x), bounds.size.h, labels);
}

static void draw_tiebreak_row(GContext *ctx, int x, int w) {
  int text_y = s_layout->tiebreak_text_y;
  graphics_draw_text(ctx, "Tiebreakers", s_header_font, GRect(x, -2, w, text_y + 4),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, "Pts > RW > W > H2H > GD > GF > GA", s_status_font,
                     GRect(x, text_y, w, s_layout->tiebreak_row_h - text_y),
                     GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
}

static void standings_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  if (s_standing_count == 0) {
    menu_cell_basic_draw(ctx, cell, "Standings", s_standings_status, NULL);
    return;
  }
  GRect bounds = layer_get_bounds(cell);
  int x = MARGIN;
  int w = bounds.size.w - 2 * MARGIN;
  if (index->row >= s_standing_count) {
    draw_tiebreak_row(ctx, x, w);
    return;
  }
  Standing *s = &s_standings[index->row];
  const Layout *l = s_layout;
  int name_x = x + l->rank_w + 4;

  graphics_draw_text(ctx, s->rank, s_team_font, GRect(x, l->text_dy, l->rank_w, l->line_h),
                     GTextOverflowModeFill, GTextAlignmentRight, NULL);
  draw_team_name(ctx, s->team, name_x, 0, w - (name_x - x) - l->pts_w);
  graphics_draw_text(ctx, s->points, s_team_font,
                     GRect(x + w - l->pts_w, l->text_dy, l->pts_w, l->line_h),
                     GTextOverflowModeFill, GTextAlignmentRight, NULL);

  char record[3 * STAT_LEN + 2];
  snprintf(record, sizeof(record), "%s-%s-%s", s->wins, s->losses, s->ot_losses);
  const char *values[NUM_STAT_COLUMNS] = {
    s->games_played, record, s->reg_wins, s->diff,
  };
  // Starts under the logo (not after it) and uses the full width, so more
  // columns fit.
  draw_stat_columns(ctx, s_status_font, name_x, l->line_h - 3, w - (name_x - x),
                    l->standings_row_h - l->line_h + 3, values);
}

static void remove_window(void *window) {
  window_stack_remove((Window *)window, false);
}

static void pop_window(void *window) {
  window_stack_remove((Window *)window, true);
}

// Switch from the current window to the other one. Windows are removed on the
// next tick: removing one now would destroy its MenuLayer while that layer is
// still handling the click.
static void swap_window(Window *show, Window *hide) {
  if (window_stack_contains_window(show)) {
    // The other screen is underneath (stacked earlier), so just go back to it.
    app_timer_register(0, pop_window, hide);
  } else if (s_back_mode == BACK_PREVIOUS) {
    window_stack_push(show, true);
  } else {
    // Replace the current window rather than stacking them.
    window_stack_push(show, true);
    app_timer_register(0, remove_window, hide);
  }
}

// The selection stops at the last team: the tiebreak row is only for reading.
// Centering the last team scrolls far enough to show it anyway.
static void standings_selection_will_change(MenuLayer *menu, MenuIndex *new_index,
                                            MenuIndex old_index, void *context) {
  if (s_standing_count > 0 && new_index->row >= s_standing_count) *new_index = old_index;
}

// Select switches to the schedule; a long press reloads the standings.
static void standings_select_click(MenuLayer *menu, MenuIndex *index, void *context) {
  swap_window(s_window, s_standings_window);
}

static void standings_select_long_click(MenuLayer *menu, MenuIndex *index, void *context) {
  request_standings();
  vibes_short_pulse();
}

static void standings_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_standings_menu = menu_layer_create(layer_get_bounds(root));
  menu_layer_set_callbacks(s_standings_menu, NULL, (MenuLayerCallbacks) {
    .get_num_rows = standings_num_rows,
    .get_cell_height = standings_cell_height,
    .get_header_height = standings_header_height,
    .draw_header = standings_draw_header,
    .draw_row = standings_draw_row,
    .select_click = standings_select_click,
    .select_long_click = standings_select_long_click,
    .selection_will_change = standings_selection_will_change,
  });
  style_menu(s_standings_menu);
  menu_layer_set_click_config_onto_window(s_standings_menu, window);
  layer_add_child(root, menu_layer_get_layer(s_standings_menu));
  request_standings();
}

static void standings_window_unload(Window *window) {
  menu_layer_destroy(s_standings_menu);
  s_standings_menu = NULL;
}

// ---------- Game list ----------

static uint16_t get_num_rows(MenuLayer *menu, uint16_t section, void *context) {
  return s_game_count > 0 ? s_game_count : 1;
}

// Height of a game's date/status text, which wraps to a second line when it's
// too long for one (two lines at most).
static int subtitle_height(const char *subtitle, int w) {
  int max_h = 2 * s_layout->status_line_h;
  GSize size = graphics_text_layout_get_content_size(
      subtitle, s_status_font, GRect(0, 0, w, max_h + 8),
      GTextOverflowModeWordWrap, GTextAlignmentLeft);
  return size.h < max_h ? size.h : max_h;
}

static int16_t get_cell_height(MenuLayer *menu, MenuIndex *index, void *context) {
  if (s_game_count == 0) return EMPTY_ROW_HEIGHT;
  int w = layer_get_bounds(menu_layer_get_layer(menu)).size.w - 2 * MARGIN;
  int h = 2 * s_layout->line_h + subtitle_height(s_games[index->row].subtitle, w) + 2;
  return h > s_layout->row_h ? h : s_layout->row_h;
}

// One team line: [logo] Name ........ score
static void draw_team(GContext *ctx, int x, int y, int w, const char *team, const char *score) {
  const Layout *l = s_layout;
  draw_team_name(ctx, team, x, y, w - l->score_w);
  // Scores use a bigger font so they stand out; shifting the box up keeps the
  // digits inside the line.
  graphics_draw_text(ctx, score, s_score_font,
                     GRect(x + w - l->score_w, y + l->score_dy, l->score_w, l->score_h),
                     GTextOverflowModeFill, GTextAlignmentRight, NULL);
}

static void draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  if (s_game_count == 0) {
    menu_cell_basic_draw(ctx, cell, "MASL Scores", s_status, NULL);
    return;
  }
  Game *g = &s_games[index->row];
  GRect bounds = layer_get_bounds(cell);
  int x = MARGIN;
  int w = bounds.size.w - 2 * MARGIN;
  int line_h = s_layout->line_h;
  draw_team(ctx, x, 0, w, g->away, g->away_score);
  draw_team(ctx, x, line_h, w, g->home, g->home_score);
  graphics_draw_text(ctx, g->subtitle, s_status_font,
                     GRect(x, 2 * line_h - 2, w, bounds.size.h - 2 * line_h + 2),
                     GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
}

// Select switches to the standings; a long press refreshes the schedule.
static void select_click(MenuLayer *menu, MenuIndex *index, void *context) {
  swap_window(s_standings_window, s_window);
}

static void select_long_click(MenuLayer *menu, MenuIndex *index, void *context) {
  request_refresh();
  vibes_short_pulse();
}

// ---------- Window ----------

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_menu_layer = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks) {
    .get_num_rows = get_num_rows,
    .get_cell_height = get_cell_height,
    .draw_row = draw_row,
    .select_click = select_click,
    .select_long_click = select_long_click,
  });
  style_menu(s_menu_layer);
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  if (s_games_selection.row < get_num_rows(s_menu_layer, 0, NULL)) {
    menu_layer_set_selected_index(s_menu_layer, s_games_selection, MenuRowAlignCenter, false);
  }
  layer_add_child(root, menu_layer_get_layer(s_menu_layer));
}

static void window_unload(Window *window) {
  s_games_selection = menu_layer_get_selected_index(s_menu_layer);
  menu_layer_destroy(s_menu_layer);
  s_menu_layer = NULL;
}

// ---------- Demo mode ----------

#ifdef MASL_DEMO
// Made-up data for store screenshots, in the same format the phone sends.
// The schedule has a final, a live game and upcoming games (Dec 2026).
static const char s_demo_games[] =
    "Strykers|4|Sockers|7|Dec 4 Final\n"
    "Comets|4|Ambush|6|LIVE Dec 5 3rd on Golazo\n"
    "Blast||Spirits||Dec 6 3:05pm EST on YouTube\n"
    "Wave||Stars||Dec 6 9:05pm EST on Yahoo\n"
    "UCFC||Blast||Dec 7 1:05pm EST on MASL+\n"
    "Ambush||Wave||Dec 12 8:05pm EST on SI";

// rank|team|gp|w|l|ot|pts|rw|diff. Points are 3 per regulation win, 2 per
// other win and 1 per OT loss; wins, losses and goal differential balance.
static const char s_demo_standings[] =
    "1|Ambush|6|5|1|0|14|4|12\n"
    "2|Sockers|6|4|1|1|13|4|9\n"
    "3|Blast|5|4|1|0|11|3|7\n"
    "4|Comets|6|3|2|1|10|3|3\n"
    "5|Wave|5|3|2|0|8|2|1\n"
    "6|Strykers|6|2|3|1|7|2|-2\n"
    "7|Spirits|5|2|3|0|5|1|-5\n"
    "8|Stars|5|1|3|1|4|1|-11\n"
    "9|UCFC|4|0|3|1|1|0|-14";

// Must match SCENES in tools/screenshots.sh and the cases in demo_scene().
#define DEMO_SCENES 4
static int s_demo_scene = 0;

// Shows one window and takes the other off the stack, without animation.
static void demo_show(Window *show, Window *hide) {
  if (!window_stack_contains_window(show)) window_stack_push(show, false);
  if (window_stack_contains_window(hide)) window_stack_remove(hide, false);
}

static void demo_select_game(int row) {
  s_games_selection = (MenuIndex) { .section = 0, .row = row };
  if (s_menu_layer) {
    menu_layer_set_selected_index(s_menu_layer, s_games_selection, MenuRowAlignCenter, false);
  }
}

// 1 schedule: default text and highlight, the live Ambush game selected
// 2 standings: default text
// 3 jumbo-schedule: Jumbo text, mint green highlight, the live game selected
// 4 jumbo-standings: Jumbo text, mint green highlight, abbreviated names
static void demo_scene(int scene) {
  s_demo_scene = scene;
  bool jumbo = scene >= 2;
  set_text_size(jumbo ? 2 : 0);
  set_long_names(scene == 3 ? LONG_NAMES_ABBREVIATE : LONG_NAMES_SHRINK);
  set_highlight(jumbo ? 0x55FFAA : DEFAULT_HIGHLIGHT);
  switch (scene) {
    case 0:
    case 2:
      demo_select_game(1);
      demo_show(s_window, s_standings_window);
      break;
    case 1:
    case 3:
      demo_show(s_standings_window, s_window);
      break;
  }
  if (s_menu_layer) menu_layer_reload_data(s_menu_layer);
  if (s_standings_menu) menu_layer_reload_data(s_standings_menu);
}

static void demo_tap(AccelAxisType axis, int32_t direction) {
  demo_scene((s_demo_scene + 1) % DEMO_SCENES);
}

static void demo_init(void) {
  parse_games(s_demo_games);
  s_status[0] = '\0';
  parse_standings(s_demo_standings);
  s_standings_status[0] = '\0';
  demo_scene(0);
  accel_tap_service_subscribe(demo_tap);
}
#endif

static void init(void) {
  // Fonts, logos and colors are shared by both windows, so they live as long
  // as the app rather than either window.
  set_text_size(load_text_size());
  set_back_mode(load_back_mode());
  set_long_names(load_long_names());
  load_logos();
  set_highlight(load_highlight());

#if defined(PBL_TOUCH)
  // Let a finger scroll both menus; a tap acts like Select. Apps are opted
  // out by default.
  app_touch_navigation_enable(true);
#endif

  s_standings_window = window_create();
  window_set_window_handlers(s_standings_window, (WindowHandlers) {
    .load = standings_window_load,
    .unload = standings_window_unload,
  });

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload,
  });
#ifdef MASL_DEMO
  demo_init();  // pushes the first scene's window
#else
  window_stack_push(s_window, true);
#endif

  app_message_register_inbox_received(inbox_received);
  app_message_register_inbox_dropped(inbox_dropped);
  app_message_open(4096, 64);
}

static void deinit(void) {
#ifdef MASL_DEMO
  accel_tap_service_unsubscribe();
#endif
  window_destroy(s_window);
  window_destroy(s_standings_window);
  unload_logos();
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
