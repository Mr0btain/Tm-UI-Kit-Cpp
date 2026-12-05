// tm-image-diff: compares a screenshot with its reference, or puts two images side by side.
//
//   tm-image-diff compare EXPECTED ACTUAL [--diff OUT] [--tolerance N] [--max-fraction F]
//       A pixel differs when any channel is more than N (0-255, default 24) apart. Fails (exit 1) when more than F
//       of the pixels (default 0.002, so 0.2%) differ, or the sizes don't match; writes OUT with the differing
//       pixels in red over a faded ACTUAL. Exit 2 when an image can't be read.
//   tm-image-diff side-by-side LEFT RIGHT OUT [--gap N]
//       LEFT and RIGHT next to each other, top aligned, on a mid gray

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image.h>
#include <stb_image_write.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> rgba;

    unsigned char* at(int x, int y) { return rgba.data() + (std::size_t(y) * width + x) * 4; }
    const unsigned char* at(int x, int y) const { return rgba.data() + (std::size_t(y) * width + x) * 4; }
};

bool load(const char* path, Image& image)
{
    int channels = 0;
    unsigned char* pixels = stbi_load(path, &image.width, &image.height, &channels, 4);
    if (!pixels) {
        std::fprintf(stderr, "Couldn't read %s: %s\n", path, stbi_failure_reason());
        return false;
    }
    image.rgba.assign(pixels, pixels + std::size_t(image.width) * image.height * 4);
    stbi_image_free(pixels);
    return true;
}

bool save(const std::string& path, const Image& image)
{
    if (stbi_write_png(path.c_str(), image.width, image.height, 4, image.rgba.data(), image.width * 4))
        return true;
    std::fprintf(stderr, "Couldn't write %s\n", path.c_str());
    return false;
}

const char* option(int argc, char** argv, const char* name, const char* fallback)
{
    for (int i = 0; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], name) == 0)
            return argv[i + 1];
    return fallback;
}

int compare(int argc, char** argv)
{
    if (argc < 4) {
        std::fprintf(stderr, "Usage: tm-image-diff compare EXPECTED ACTUAL [--diff OUT] [--tolerance N] [--max-fraction F]\n");
        return 2;
    }
    Image expected, actual;
    if (!load(argv[2], expected) || !load(argv[3], actual))
        return 2;
    const int tolerance = std::atoi(option(argc, argv, "--tolerance", "24"));
    const double maxFraction = std::atof(option(argc, argv, "--max-fraction", "0.002"));
    const char* diffPath = option(argc, argv, "--diff", nullptr);

    if (expected.width != actual.width || expected.height != actual.height) {
        std::printf("different sizes: expected %dx%d, got %dx%d\n", expected.width, expected.height, actual.width, actual.height);
        if (diffPath)
            save(diffPath, actual);
        return 1;
    }

    Image diff = actual;
    std::size_t differing = 0;
    int largest = 0;
    for (int y = 0; y < actual.height; ++y) {
        for (int x = 0; x < actual.width; ++x) {
            const unsigned char* a = expected.at(x, y);
            const unsigned char* b = actual.at(x, y);
            int most = 0;
            for (int c = 0; c < 4; ++c)
                most = std::max(most, std::abs(int(a[c]) - int(b[c])));
            largest = std::max(largest, most);
            unsigned char* d = diff.at(x, y);
            if (most > tolerance) {
                ++differing;
                d[0] = 255, d[1] = 0, d[2] = 0, d[3] = 255;
            } else {
                // Faded, so the red stands out
                for (int c = 0; c < 3; ++c)
                    d[c] = static_cast<unsigned char>(d[c] / 4 + 96);
                d[3] = 255;
            }
        }
    }
    const double fraction = double(differing) / (double(actual.width) * actual.height);
    const bool same = fraction <= maxFraction;
    std::printf("%s: %zu pixels (%.3f%%) differ by more than %d, the most by %d\n", same ? "same" : "different", differing,
        fraction * 100.0, tolerance, largest);
    if (diffPath && differing > 0)
        save(diffPath, diff);
    return same ? 0 : 1;
}

int sideBySide(int argc, char** argv)
{
    if (argc < 5) {
        std::fprintf(stderr, "Usage: tm-image-diff side-by-side LEFT RIGHT OUT [--gap N]\n");
        return 2;
    }
    Image left, right;
    if (!load(argv[2], left) || !load(argv[3], right))
        return 2;
    const int gap = std::atoi(option(argc, argv, "--gap", "24"));
    Image out;
    out.width = left.width + gap + right.width;
    out.height = std::max(left.height, right.height);
    out.rgba.assign(std::size_t(out.width) * out.height * 4, 128);
    for (std::size_t i = 3; i < out.rgba.size(); i += 4)
        out.rgba[i] = 255;
    auto paste = [&out](const Image& image, int left) {
        for (int y = 0; y < image.height; ++y)
            std::memcpy(out.at(left, y), image.at(0, y), std::size_t(image.width) * 4);
    };
    paste(left, 0);
    paste(right, left.width + gap);
    return save(argv[4], out) ? 0 : 2;
}

} // namespace

int main(int argc, char** argv)
{
    const std::string command = argc > 1 ? argv[1] : "";
    if (command == "compare")
        return compare(argc, argv);
    if (command == "side-by-side")
        return sideBySide(argc, argv);
    std::fprintf(stderr, "Usage: tm-image-diff compare|side-by-side ...\n");
    return 2;
}
