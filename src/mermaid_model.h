#ifndef MDV_MERMAID_MODEL_H
#define MDV_MERMAID_MODEL_H

/* Native Mermaid diagrams: the data shared by the parser
 * (mermaid_parse.c), the layout (mermaid_layout.c) and the drawing
 * (mermaid_render.c).
 *
 *   source text --parse--> MermaidDoc --layout--> MermaidScene --render--> SDL
 *
 * The parser and the layout are plain C (no fonts, no renderer); the layout
 * measures text through a callback. A scene is a flat list of shapes,
 * paths and one-line texts in diagram pixels, with colours given as theme
 * roles so a light/dark switch needs no new layout. */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* ---------------------------------------------------------------- arena -- */

/* Every string and small object of a parsed diagram lives in one arena,
 * freed at once. */
typedef struct MermaidArena {
    struct MermaidChunk *head;
} MermaidArena;

void *mermaid_alloc(MermaidArena *a, size_t n);              /* zeroed */
char *mermaid_strndup(MermaidArena *a, const char *s, size_t n);
void mermaid_arena_free(MermaidArena *a);

/* Growable array of `type`, grown with mermaid_grow(). */
#define MERMAID_VEC(type) struct { type *v; int n, cap; }
void *mermaid_grow(void *ptr, int *cap, int need, size_t elem);
#define MERMAID_PUSH(vec) \
    (((vec).n >= (vec).cap ? (void)((vec).v = mermaid_grow((vec).v, &(vec).cap, (vec).n + 1, sizeof *(vec).v)) : (void)0), \
     &(vec).v[(vec).n++])

/* --------------------------------------------------------------- styles -- */

enum {
    MERMAID_SET_FILL = 1, MERMAID_SET_STROKE = 2, MERMAID_SET_COLOR = 4,
    MERMAID_SET_WIDTH = 8, MERMAID_SET_DASH = 16,
};

/* style / classDef / linkStyle: fill, stroke, text colour (0xRRGGBBAA). */
typedef struct MermaidStyle {
    uint32_t fill, stroke, color;
    float stroke_w;
    uint8_t set;              /* MERMAID_SET_* */
    bool dashed;
} MermaidStyle;

/* ------------------------------------------------------------ flowchart -- */

typedef enum MermaidShape {
    MERMAID_RECT,
    MERMAID_ROUND,            /* id(text) */
    MERMAID_STADIUM,          /* id([text]) */
    MERMAID_SUBROUTINE,       /* id[[text]] */
    MERMAID_CYLINDER,         /* id[(text)] */
    MERMAID_CIRCLE,           /* id((text)) */
    MERMAID_DCIRCLE,          /* id(((text))) */
    MERMAID_ASYM,             /* id>text] */
    MERMAID_DIAMOND,          /* id{text} */
    MERMAID_HEXAGON,          /* id{{text}} */
    MERMAID_LEAN_R,           /* id[/text/] */
    MERMAID_LEAN_L,           /* id[\text\] */
    MERMAID_TRAP,             /* id[/text\] */
    MERMAID_TRAP_ALT,         /* id[\text/] */
    MERMAID_ELLIPSE,          /* sequence: not a flowchart shape */
    MERMAID_SHAPE_COUNT
} MermaidShape;

typedef enum MermaidDir { MERMAID_TB, MERMAID_BT, MERMAID_LR, MERMAID_RL } MermaidDir;

typedef enum MermaidLine { MERMAID_SOLID, MERMAID_DOTTED, MERMAID_THICK, MERMAID_INVISIBLE } MermaidLine;

typedef enum MermaidHead {
    MERMAID_HEAD_NONE,
    MERMAID_HEAD_ARROW,       /* filled triangle */
    MERMAID_HEAD_OPEN,        /* two strokes (sequence async) */
    MERMAID_HEAD_CIRCLE,
    MERMAID_HEAD_CROSS,
} MermaidHead;

typedef struct MermaidNode {
    const char *id;
    const char *label;        /* '\n' separates lines */
    MermaidShape shape;
    int sub;                  /* innermost subgraph, -1 = none */
    MermaidStyle style;
    bool shaped;              /* had a shape or label (not just referenced) */
    bool dead;                /* stood for a subgraph; edges were moved off it */
} MermaidNode;

typedef struct MermaidEdge {
    int from, to;             /* node indices */
    const char *label;        /* NULL = none */
    MermaidLine line;
    MermaidHead head_from, head_to;
    int extra;                /* ranks beyond the minimum (`--->`) */
    MermaidStyle style;
} MermaidEdge;

typedef struct MermaidSub {
    const char *id;
    const char *title;
    int parent;               /* -1 = top level */
} MermaidSub;

typedef struct MermaidClass {
    const char *name;
    MermaidStyle style;
} MermaidClass;

typedef struct MermaidFlow {
    MermaidDir dir;
    MERMAID_VEC(MermaidNode) nodes;
    MERMAID_VEC(MermaidEdge) edges;
    MERMAID_VEC(MermaidSub) subs;
    MERMAID_VEC(MermaidClass) classes;
} MermaidFlow;

/* ------------------------------------------------------------- sequence -- */

typedef struct MermaidActor {
    const char *id;
    const char *label;
    bool stick;               /* `actor`: a stick figure instead of a box */
} MermaidActor;

typedef enum MermaidSeqKind {
    MERMAID_SEQ_MESSAGE,
    MERMAID_SEQ_NOTE,
    MERMAID_SEQ_ACTIVATE,
    MERMAID_SEQ_DEACTIVATE,
    MERMAID_SEQ_BLOCK,        /* loop / alt / opt / par / critical / break / rect */
    MERMAID_SEQ_ELSE,         /* else / and / option */
    MERMAID_SEQ_END,
} MermaidSeqKind;

enum { MERMAID_NOTE_LEFT, MERMAID_NOTE_RIGHT, MERMAID_NOTE_OVER };

typedef struct MermaidSeqEvent {
    MermaidSeqKind kind;
    int a, b;                 /* actors (message: from, to; note: span) */
    const char *text;         /* message / note text, block condition */
    const char *keyword;      /* block: "loop", "alt", ...; NULL for rect */
    MermaidLine line;         /* message: solid or dotted */
    MermaidHead head;         /* message end */
    bool head_both;           /* <<->> */
    int8_t act_to, act_from;  /* message: +1 activates the target, -1 ends the source's */
    uint8_t note_pos;         /* MERMAID_NOTE_* */
    uint32_t rect_color;      /* rect rgb(...) background, 0xRRGGBBAA */
    int number;               /* autonumber, 0 = none */
} MermaidSeqEvent;

typedef struct MermaidSeq {
    MERMAID_VEC(MermaidActor) actors;
    MERMAID_VEC(MermaidSeqEvent) events;
} MermaidSeq;

/* ------------------------------------------------------------- document -- */

typedef enum MermaidKind { MERMAID_FLOWCHART, MERMAID_SEQUENCE } MermaidKind;

typedef struct MermaidDoc {
    MermaidKind kind;
    const char *title;        /* front matter `title:` or `title` statement */
    MermaidFlow flow;
    MermaidSeq seq;
    MermaidArena arena;
} MermaidDoc;

/* ---------------------------------------------------------------- scene -- */

/* Colours of a scene, resolved from the theme at draw time. */
typedef enum MermaidRole {
    MERMAID_NONE,             /* not drawn */
    MERMAID_CUSTOM,           /* MermaidPaint.rgba */
    MERMAID_NODE_FILL,
    MERMAID_NODE_STROKE,
    MERMAID_TEXT,
    MERMAID_LINE,
    MERMAID_CLUSTER_FILL,
    MERMAID_CLUSTER_STROKE,
    MERMAID_NOTE_FILL,
    MERMAID_NOTE_STROKE,
    MERMAID_LABEL_BG,
    MERMAID_ACTIVATION_FILL,
    MERMAID_FRAME_STROKE,
    MERMAID_FRAME_LABEL,
    MERMAID_BG,               /* the block's background (numbers in dots) */
    MERMAID_ROLE_COUNT
} MermaidRole;

typedef struct MermaidPaint {
    uint8_t role;             /* MermaidRole */
    uint32_t rgba;            /* MERMAID_CUSTOM */
} MermaidPaint;

typedef enum MermaidPrimKind { MERMAID_PRIM_SHAPE, MERMAID_PRIM_PATH, MERMAID_PRIM_TEXT } MermaidPrimKind;

typedef struct MermaidPrim {
    uint8_t kind;             /* MermaidPrimKind */
    uint8_t shape;            /* MermaidShape (shapes) */
    uint8_t head0, head1;     /* MermaidHead at the path's start / end */
    bool dashed;              /* path or shape outline: dotted */
    bool closed;              /* path: a polygon outline */
    bool bold;                /* text */
    bool center;              /* text: x is the centre, else the left edge */
    MermaidPaint fill, stroke;
    float stroke_w;
    float x, y, w, h;         /* shape box; text: anchor x, top y */
    int first_pt, npts;       /* path: points (x, y pairs) in MermaidScene.pts */
    const char *text;         /* text: one line, not NUL-terminated */
    uint32_t len;
} MermaidPrim;

typedef struct MermaidScene {
    MERMAID_VEC(MermaidPrim) prims;
    MERMAID_VEC(float) pts;
    float w, h;               /* size of the whole drawing */
    float font_px;            /* text size the layout measured with */
} MermaidScene;

void mermaid_scene_free(MermaidScene *s);

#endif
