/* Whole Cast Hop Peak Lines' numbers, written by scripts/whole_cast_hop_peak_lines.py
 * from a vanilla ISO: rerun it with --write rather than editing this.
 *
 * Each kind's short hop and full hop line above the floor it hops from, Mario to
 * Roy: the top of the character at the hop's peak (scripts/jump_tops.py, the events'
 * JumpTops), or for Fox and Falco the highest laser the hop can shoot (as their own
 * Hop Peak Lines codes), and for Samus a super missile from the hop's apex. Then the
 * highest double jump's: from the full hop's apex, the top of the character in its
 * double jump, or Fox's and Falco's laser, or Samus's missile. Then
 * Kirby's and Jigglypuff's for each of their five jumps in the air, each from the
 * last one's apex, the first the same as their highest double jump. Then each legal
 * stage: its external ID, its platform lines (NO_LINE: none) and the main floor's
 * height at x = 0. */
#define HOP_KINDS 27
#define MULTI_JUMPS 5
#define PLATFORMS 3
#define NO_LINE 0xFF

static const float hop_heights[HOP_KINDS][3] = {
    {25.423728f, 43.327820f, 67.920336f},     /* Mario */
    {20.197140f, 40.827142f, 81.031146f},     /* Fox: lasers, B on frames 2 and 8 */
    {33.982312f, 55.235334f, 80.928294f},     /* Captain Falcon */
    {42.289614f, 64.471550f, 86.542303f},     /* Donkey Kong */
    {25.359091f, 38.859091f, 62.526153f},     /* Kirby */
    {32.220059f, 53.151846f, 81.127779f},     /* Bowser */
    {29.173741f, 48.583214f, 67.416979f},     /* Link */
    {37.004538f, 46.834569f, 84.904869f},     /* Sheik */
    {24.597120f, 47.298111f, 94.275262f},     /* Ness */
    {29.716201f, 44.596149f, 76.401937f},     /* Peach */
    {23.502877f, 45.637720f, 78.227002f},     /* Popo */
    {23.502877f, 45.637720f, 78.227002f},     /* Nana: Popo's */
    {26.664497f, 44.067290f, 73.405641f},     /* Pikachu */
    {32.668604f, 44.382600f, 70.506596f},     /* Samus: super missiles, 9.9186 over TopN */
    {34.472794f, 49.982558f, 108.114108f},    /* Yoshi */
    {20.515985f, 31.865353f, 56.032991f},     /* Jigglypuff */
    {28.336194f, 49.038376f, 108.486067f},    /* Mewtwo */
    {31.382673f, 59.598828f, 90.144836f},     /* Luigi */
    {31.110491f, 52.150993f, 76.759898f},     /* Marth */
    {31.780802f, 44.761850f, 65.272995f},     /* Zelda */
    {26.092625f, 48.232298f, 68.902786f},     /* Young Link */
    {25.533728f, 43.437820f, 67.920367f},     /* Dr. Mario */
    {20.760109f, 60.820107f, 102.598104f},    /* Falco: lasers, B on frames 2 and 14 */
    {23.449353f, 43.930846f, 75.303887f},     /* Pichu */
    {21.079012f, 39.079011f, 66.011486f},     /* Mr. Game & Watch */
    {38.267656f, 46.867908f, 64.693874f},     /* Ganondorf */
    {26.941976f, 47.268138f, 65.647390f},     /* Roy */
};
static const float multi_heights[2][MULTI_JUMPS] = {
    {62.526153f, 85.997550f, 103.319037f, 117.230265f, 127.097839f}, /* Kirby */
    {56.032991f, 74.343481f, 89.858506f, 102.975794f, 113.927094f}, /* Jigglypuff */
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
