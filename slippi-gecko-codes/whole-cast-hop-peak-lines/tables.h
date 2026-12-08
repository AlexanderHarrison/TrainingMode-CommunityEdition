/* Whole Cast Hop Peak Lines' numbers, written by scripts/whole_cast_hop_peak_lines.py
 * from a vanilla ISO: rerun it with --write rather than editing this.
 *
 * Each kind's short hop and full hop line above the floor it hops from, Mario to
 * Roy: the top of the character at the hop's peak (scripts/jump_tops.py, the events'
 * JumpTops), or for Fox and Falco the highest laser the hop can shoot (as their own
 * Hop Peak Lines codes). Then each legal stage: its external ID, its platform lines
 * (NO_LINE: none) and the main floor's height at x = 0. */
#define HOP_KINDS 27
#define PLATFORMS 3
#define NO_LINE 0xFF

static const float hop_heights[HOP_KINDS][2] = {
    {25.423728f, 43.327820f},   /* Mario */
    {20.197140f, 40.827142f},   /* Fox: lasers, B on frames 2 and 8 */
    {33.982312f, 55.235334f},   /* Captain Falcon */
    {42.289614f, 64.471550f},   /* Donkey Kong */
    {25.359091f, 38.859091f},   /* Kirby */
    {32.220059f, 53.151846f},   /* Bowser */
    {29.173741f, 48.583214f},   /* Link */
    {37.004538f, 46.834569f},   /* Sheik */
    {24.597120f, 47.298111f},   /* Ness */
    {29.716201f, 44.596149f},   /* Peach */
    {23.502877f, 45.637720f},   /* Popo */
    {23.502877f, 45.637720f},   /* Nana: Popo's */
    {26.664497f, 44.067290f},   /* Pikachu */
    {36.922508f, 48.521572f},   /* Samus */
    {34.472794f, 49.982558f},   /* Yoshi */
    {20.515985f, 31.865353f},   /* Jigglypuff */
    {28.336194f, 49.038376f},   /* Mewtwo */
    {31.382673f, 59.598828f},   /* Luigi */
    {31.110491f, 52.150993f},   /* Marth */
    {31.780802f, 44.761850f},   /* Zelda */
    {26.092625f, 48.232298f},   /* Young Link */
    {25.533728f, 43.437820f},   /* Dr. Mario */
    {20.760109f, 60.820107f},   /* Falco: lasers, B on frames 2 and 14 */
    {23.449353f, 43.930846f},   /* Pichu */
    {21.079012f, 39.079011f},   /* Mr. Game & Watch */
    {38.267656f, 46.867908f},   /* Ganondorf */
    {26.941976f, 47.268138f},   /* Roy */
};

typedef struct HopStage {
    unsigned char id, lines[PLATFORMS];
    float main;
} HopStage;
static const HopStage hop_stages[] = {
    {2, {0x00, 0x01, 0x02}, 0.002775f},     /* Fountain of Dreams */
    {3, {0x23, 0x24, 0xFF}, 0.000000f},     /* Pokemon Stadium */
    {8, {0x01, 0x04, 0x05}, 0.000000f},     /* Yoshi's Story */
    {28, {0x00, 0x01, 0x02}, 0.008800f},    /* Dream Land */
    {31, {0x02, 0x03, 0x04}, 0.000000f},    /* Battlefield */
    {32, {0xFF, 0xFF, 0xFF}, 0.000000f},    /* Final Destination */
};
