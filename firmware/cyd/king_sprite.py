"""Built-in fallback portrait for Rowanvale when the King SD art is unavailable."""

PALETTE = {
    ".": 0xf81f, "#": 0x2104, "g": 0xfda5, "h": 0xffda,
    "r": 0xb0c3, "R": 0x6803, "s": 0x75a7, "S": 0x3c65,
    "e": 0xffe0, "w": 0xffff, "b": 0x7430, "m": 0x9cf3,
}

# The crown, face, mantle and sword are drawn in the same pixel grid.
ROWS = (
    "....g...g...g....",
    "....gg.gg.ggg....",
    "....ghgggggsg....",
    "....#ggggggg#....",
    "...#SSssssssS#...",
    "..#SssssssssssS#.",
    "..#ss#ess#esssS#.",
    "...#ssssssssss#..",
    "...#ssSssSsssS#..",
    "....#ssssssS#....",
    ".....##ss##......",
    "....#gRRRRg#.....",
    "...#rRrggrRr#....",
    "..#srRrgrrRrs#...",
    "..#ssRrrrrRss#...",
    "...#SRrggRrS#....",
    "....#RrrrrR#.....",
    "...#rRrrrrRr#....",
    "..#rrRRRRRRrr#...",
    "..#rRRrrrrRRr#...",
    "...##########....",
    "....#bmb#bmb#....",
    "...#bbb##bbb#....",
)


def header():
    width, height = 28, 26
    frames = []
    for frame in range(6):
        grid = [["."] * width for _ in range(height)]
        bob = 1 if frame in (1, 2, 4) else 0
        for y, row in enumerate(ROWS):
            for x, pixel in enumerate(row):
                grid[y + bob][x + 3] = pixel
        # Sword beside the mantle.
        for y in range(5 + bob, 16 + bob):
            grid[y][23] = "m" if y > 5 else "w"
            grid[y][24] = "#"
        grid[16 + bob][21:26] = list("gggg#")
        grid[17 + bob][23] = "b"
        grid[18 + bob][23] = "#"
        frames.append([PALETTE[p] for row in grid for p in row])
    pixels = ",\n".join("{" + ",".join(map(str, frame)) + "}" for frame in frames)
    return (
        "#pragma once\nconstexpr uint16_t petTransparent=0xf81f;\n"
        "constexpr int petArtWidth=28, petArtHeight=26;\n"
        "constexpr int petIdleHeight=23, petIdleFeet=24, petIdleCenterX=14;\n"
        "constexpr uint32_t idleFrameMs[6]={180,180,180,180,180,180};\n"
        "const uint16_t kingFallbackArt[6][petArtWidth*petArtHeight] PROGMEM={\n"
        + pixels + "\n};\n"
    )
