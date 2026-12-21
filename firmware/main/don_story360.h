#pragma once

#define DON_STORY_SCENES 6
typedef struct {
    const char *title, *line, *prompt;
    unsigned effect;
} don_story_scene_t;

static const don_story_scene_t don_story_scenes[DON_STORY_SCENES] = {
    {"Tres cerditos", "Los hermanos salen a construir sus casas.", "Toca a los cerditos.", 9},
    {"La casa de paja", "El lobo sopla y la paja sale volando.", "Toca: el lobo llega y sopla.", 7},
    {"La casa de madera", "El lobo toca la puerta y sopla.", "Toca: toc toc... y sopla.", 6},
    {"La casa de ladrillo", "Los tres ponen el ultimo ladrillo.", "Toca para ponerlo.", 8},
    {"Sopla, que sopla", "El lobo sopla. Esta casa ni se mueve.", "Toca: sopla y la casa resiste.", 10},
    {"Sopa para cuatro", "Comparten la sopa y festejan juntos.", "Toca para festejar.", 4}
};
