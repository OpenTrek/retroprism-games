// In 1024x768 reference coordinates, sample the objective text, hull and blue strategic grid.
// Check the game output before writing the captures, never a previous session's PNG.
static void checkMission(retro::gl::Context &ctx, unsigned phase, unsigned batches, unsigned w,
                         unsigned h) {
    if (phase != 8 && phase != 13 && phase != 16)
        return;
    std::vector<unsigned char> pixels(w * h * 4);
    ctx.readBGRA(pixels.data(), w, h);
    unsigned text = 0, hull = 0, grid = 0;
    for (unsigned y = 0; y < 768; y++) {
        for (unsigned x = 0; x < 1024; x++) {
            auto pt = uiPoint(w, h, x, y);
            const auto *p = pixels.data() + 4 * (w * pt.y + pt.x);
            if (x >= 110 && x < 610 && y >= 148 && y < 198 && p[0] > 125 && p[1] > 125 && p[2] > 125)
                text++;
            if (x >= 110 && x < 785 && y >= 435 && y < 660 && p[0] > 125)
                hull++;
            if (x >= 410 && x < 675 && y >= 245 && y < 535 && p[2] < 15 && p[1] > 7 && p[1] < 56 &&
                p[0] > 30 && p[0] < 85)
                grid++;
        }
    }
    const char *name = phase == 8 ? "objectives" : phase == 13 ? "flight" : "tactical";
    bool valid = phase == 8 ? text > 800 : phase == 13 ? batches > 20 && hull > 4000 : grid > 40000;
    fprintf(stderr, "Mission %s: batches=%u text=%u hull=%u grid=%u\n", name, batches, text, hull, grid);
    if (!valid)
        throw std::runtime_error(std::string("Mission frame mismatch: ") + name);
    std::string path = std::string("../") + name + ".png";
    capture(ctx, w, h, path.c_str());
    fprintf(stderr, "Verified %s\n", name);
}
