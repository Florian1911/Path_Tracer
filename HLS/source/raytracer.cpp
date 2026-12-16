#include "raytracer.h"

struct Vec3 {
    float x, y, z;
    Vec3(float _x = 0, float _y = 0, float _z = 0) : x(_x), y(_y), z(_z) {}
    Vec3 operator+(const Vec3& b) const { return Vec3(x + b.x, y + b.y, z + b.z); }
    Vec3 operator-(const Vec3& b) const { return Vec3(x - b.x, y - b.y, z - b.z); }
    Vec3 operator*(const Vec3& b) const { return Vec3(x * b.x, y * b.y, z * b.z); }
    Vec3 operator*(float t) const { return Vec3(x * t, y * t, z * t); }
    Vec3 operator/(float t) const { return Vec3(x / t, y / t, z / t); }
};

float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 normalize(const Vec3& v) {
    float len = sqrtf(dot(v, v));
    return (len > 0.0f) ? (v / len) : Vec3(0, 0, 0);
}

struct Ray {
    Vec3 origin;
    Vec3 direction;
};

struct Sphere {
    Vec3 center;
    float radius;
    Vec3 albedo;
};

float rand_float(unsigned int &seed) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (float)(seed & 0x00FFFFFF) / (float)0x01000000;
}

Vec3 random_in_hemisphere(const Vec3& normal, unsigned int &seed) {
    #pragma HLS INLINE off
    Vec3 in_unit_sphere;
    for (int i = 0; i < 10; i++) {
        float rx = rand_float(seed) * 2.0f - 1.0f;
        float ry = rand_float(seed) * 2.0f - 1.0f;
        float rz = rand_float(seed) * 2.0f - 1.0f;
        Vec3 p(rx, ry, rz);
        if (dot(p, p) < 1.0f) {
            in_unit_sphere = normalize(p);
            break;
        }
    }
    if (dot(in_unit_sphere, normal) > 0.0f)
        return in_unit_sphere;
    else
        return in_unit_sphere * -1.0f;
}

bool hit_sphere(const Sphere& s, const Ray& r, float t_min, float t_max, float& t_out, Vec3& normal_out) {
    #pragma HLS INLINE off
    Vec3 oc = r.origin - s.center;
    float a = dot(r.direction, r.direction);
    float half_b = dot(oc, r.direction);
    float c = dot(oc, oc) - s.radius * s.radius;
    float discriminant = half_b * half_b - a * c;

    if (discriminant < 0.0f) return false;
    float sqrtd = sqrtf(discriminant);

    float root = (-half_b - sqrtd) / a;
    if (root < t_min || t_max < root) {
        root = (-half_b + sqrtd) / a;
        if (root < t_min || t_max < root)
            return false;
    }

    t_out = root;
    Vec3 hit_point = r.origin + r.direction * root;
    normal_out = (hit_point - s.center) / s.radius;
    return true;
}

Vec3 background(const Ray& r) {
    Vec3 unit_dir = normalize(r.direction);
    float t = 0.5f * (unit_dir.y + 1.0f);
    return Vec3(1.0f, 1.0f, 1.0f) * (1.0f - t) + Vec3(0.5f, 0.7f, 1.0f) * t;
}

Vec3 trace_ray(Ray r, const Sphere spheres[4], unsigned int &seed) {
    Vec3 attenuation(1.0f, 1.0f, 1.0f);
    const int max_depth = 5;

    for (int depth = 0; depth < max_depth; depth++) {
        float closest_so_far = 1e20f;
        bool hit_anything = false;
        Vec3 closest_normal;
        Vec3 hit_albedo;

        for (int i = 0; i < 4; i++) {
            #pragma HLS UNROLL off
            #pragma HLS PIPELINE II=2
            float t;
            Vec3 normal;
            if (hit_sphere(spheres[i], r, 0.001f, closest_so_far, t, normal)) {
                hit_anything = true;
                closest_so_far = t;
                closest_normal = normal;
                hit_albedo = spheres[i].albedo;
            }
        }

        if (hit_anything) {
            Vec3 hit_point = r.origin + r.direction * closest_so_far;
            Vec3 target = hit_point + closest_normal + random_in_hemisphere(closest_normal, seed);
            attenuation = attenuation * hit_albedo;
            r.origin = hit_point;
            r.direction = target - hit_point;
        } else {
            return attenuation * background(r);
        }
    }
    return Vec3(0.0f, 0.0f, 0.0f);
}

int compute(hls::stream<pixel_axis_t> &out_stream, int width, int height, int samples_per_pixel) {
    #pragma HLS INTERFACE axis port=out_stream
    #pragma HLS INTERFACE s_axilite port=width bundle=CTRL
    #pragma HLS INTERFACE s_axilite port=height bundle=CTRL
    #pragma HLS INTERFACE s_axilite port=samples_per_pixel bundle=CTRL
    #pragma HLS INTERFACE s_axilite port=return bundle=CTRL

    #pragma HLS ALLOCATION operation instances=fmul limit=8
    #pragma HLS ALLOCATION operation instances=fadd limit=8
    #pragma HLS ALLOCATION operation instances=fdiv limit=2
    #pragma HLS ALLOCATION function instances=sqrtf limit=2

    Sphere spheres[4] = {
        {Vec3(0.0f, -100.5f, -1.0f), 100.0f, Vec3(0.8f, 0.8f, 0.0f)},
        {Vec3(0.0f,    0.0f, -1.0f),   0.5f, Vec3(0.7f, 0.3f, 0.3f)},
        {Vec3(-1.0f,   0.0f, -1.0f),   0.5f, Vec3(0.2f, 0.2f, 0.8f)},
        {Vec3(1.0f,    0.0f, -1.0f),   0.5f, Vec3(0.8f, 0.6f, 0.2f)}
    };

    float aspect_ratio = (float)width / (float)height;
    float viewport_height = 2.0f;
    float viewport_width = aspect_ratio * viewport_height;
    float focal_length = 1.0f;

    Vec3 origin(0.0f, 0.0f, 0.0f);
    Vec3 horizontal(viewport_width, 0.0f, 0.0f);
    Vec3 vertical(0.0f, viewport_height, 0.0f);
    Vec3 lower_left_corner = origin - horizontal / 2.0f - vertical / 2.0f - Vec3(0.0f, 0.0f, focal_length);

    unsigned int seed = 123456789;

    for (int j = height - 1; j >= 0; j--) {
        #pragma HLS LOOP_TRIPCOUNT min=100 max=100
        for (int i = 0; i < width; i++) {
            #pragma HLS LOOP_TRIPCOUNT min=200 max=200
            Vec3 color(0.0f, 0.0f, 0.0f);

            for (int s = 0; s < samples_per_pixel; s++) {
                #pragma HLS LOOP_TRIPCOUNT min=10 max=10
                float u = ((float)i + rand_float(seed)) / (float)(width - 1);
                float v = ((float)j + rand_float(seed)) / (float)(height - 1);
                Ray r = {origin, lower_left_corner + horizontal * u + vertical * v - origin};
                color = color + trace_ray(r, spheres, seed);
            }

            float scale = 1.0f / (float)samples_per_pixel;
            float r_val = sqrtf(color.x * scale);
            float g_val = sqrtf(color.y * scale);
            float b_val = sqrtf(color.z * scale);

            unsigned char r_byte = (unsigned char)(fminf(fmaxf(r_val, 0.0f), 0.999f) * 256.0f);
            unsigned char g_byte = (unsigned char)(fminf(fmaxf(g_val, 0.0f), 0.999f) * 256.0f);
            unsigned char b_byte = (unsigned char)(fminf(fmaxf(b_val, 0.0f), 0.999f) * 256.0f);

            pixel_axis_t out_pixel;
            out_pixel.data = ((unsigned int)r_byte << 16) | ((unsigned int)g_byte << 8) | (unsigned int)b_byte;
            out_pixel.keep = -1;
            out_pixel.strb = -1;
            out_pixel.last = (j == 0 && i == width - 1) ? 1 : 0;

            out_stream.write(out_pixel);
        }
    }

    return 0;
}