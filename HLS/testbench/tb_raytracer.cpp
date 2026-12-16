#include <iostream>
#include <fstream>
#include "raytracer.h"

int main() {
    const int width = 200;
    const int height = 100;
    const int samples = 10;

    hls::stream<pixel_axis_t> out_stream;

    std::cout << "Lancement de la simulation du Ray Tracer..." << std::endl;
    int status = compute(out_stream, width, height, samples);

    if (status != 0) {
        std::cerr << "Erreur : la fonction n'a pas retourne 0 !" << std::endl;
        return 1;
    }

    std::ofstream img("output_hls.ppm");
    img << "P3\n" << width << " " << height << "\n255\n";

    int pixel_count = 0;
    while (!out_stream.empty()) {
        pixel_axis_t pixel = out_stream.read();
        unsigned int data = pixel.data;

        int r = (data >> 16) & 0xFF;
        int g = (data >> 8) & 0xFF;
        int b = data & 0xFF;

        img << r << " " << g << " " << b << "\n";
        pixel_count++;
    }
    img.close();

    std::cout << "Termine ! Pixels recus : " << pixel_count << " / " << (width * height) << std::endl;
    
    return (pixel_count == width * height) ? 0 : 1;
}