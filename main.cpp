#include <iostream>
#include <SDL2/SDL.h>
#include <cstdint>
#include <cstring>
#include <array>
#include <algorithm>
#include <vector>

std::uint32_t image[1024u * 768u];

struct Vector3
{
    float x;
    float y;
    float z;

    constexpr Vector3 &operator*=(float scale)
    {
        x *= scale;
        y *= scale;
        z *= scale;

        return *this;
    }

    constexpr Vector3 &operator*(float scale) const
    {
        return Vector3(*this) *= scale;
    }

    constexpr Vector3 &operator+=(const Vector3 &v)
    {
        x += v.x;
        y += v.y;
        z += v.z;
    
        return *this;
    }

    constexpr Vector3 &operator+(const Vector3 &v) const
    {
        return Vector3(*this) += v;
    }
};

struct Vector2
{
    float x;
    float y;

    constexpr Vector2 &operator*=(float scale)
    {
        x *= scale;
        y *= scale;

        return *this;
    }

    constexpr Vector2 &operator*(float scale) const
    {
        return Vector2(*this) *= scale;
    }

    constexpr Vector2 &operator+=(const Vector2 &v)
    {
        x += v.x;
        y += v.y;
    
        return *this;
    }

    constexpr Vector2 &operator+(const Vector2 &v) const
    {
        return Vector2(*this) += v;
    }

    constexpr float dot(const Vector2 &v) const
    {
        return x * v.x + y * v.y;
    }

    static constexpr float dot(const Vector2 &v1, const Vector2 &v2)
    {
        return v1.dot(v2);
    }
};

struct Vector4
{
    float x;
    float y;
    float z;
    float w;

    constexpr Vector4 &operator*=(float scale)
    {
        x *= scale;
        y *= scale;
        z *= scale;
        w *= scale;

        return *this;
    }

    constexpr Vector4 &operator*(float scale) const
    {
        return Vector4(*this) *= scale;
    }

    constexpr Vector4 &operator+=(const Vector4 &v)
    {
        x += v.x;
        y += v.y;
        z += v.z;
        w += v.w;
    
        return *this;
    }

    constexpr Vector4 &operator+(const Vector4 &v) const
    {
        return Vector4(*this) += v;
    }
};

struct Matrix2
{
    constexpr Matrix2(float a00, float a01, float a10, float a11) // First index: Row, Second index: Column
        : elements()
    {
        elements[0] = a00;
        elements[1] = a01;
        elements[2] = a10;
        elements[3] = a11;
    }

    constexpr Matrix2()
        : Matrix2(1.0f, 0.0f, 0.0f, 1.0f)
    {
    }

    constexpr float &operator[](std::size_t i)
    {
        return elements[i];
    }

    constexpr float operator[](std::size_t i) const
    {
        return elements[i];
    }

    constexpr float det() const
    {
        return elements[0] * elements[3] - elements[1] * elements[2];
    }

    constexpr Matrix2 &operator*=(float scale)
    {
        elements[0] *= scale;
        elements[1] *= scale;
        elements[2] *= scale;
        elements[3] *= scale;

        return *this;
    } 

    constexpr Matrix2 operator*(float scale) const
    {
        return Matrix2(*this) *= scale;
    }

    constexpr Matrix2 inverse(float epsilon = 0.00001f) const
    {
        if(auto det = this->det(); std::abs(det) < epsilon)
        {
            return Matrix2(elements[3], -elements[1], -elements[2], elements[0]) * (1.0f / det);        
        }

        return Matrix2(0.0f, 0.0f, 0.0f, 0.0f);
    }

    constexpr Vector2 operator*(const Vector2 &v) const
    {
        return Vector2{.x = v.x * elements[0] + v.y * elements[1], .y = v.x * elements[2] + v.y * elements[3]};
    }

    float elements[4];
};



struct Triangle
{
    Vector4 p[3];  

    Vector4 &operator[](std::size_t i)
    {
        return p[i];
    }

    Vector4 operator[](std::size_t i) const
    {
        return p[i];
    }
};

struct Triangle2D
{
    Vector2 p[3];  

    Vector2 &operator[](std::size_t i)
    {
        return p[i];
    }

    Vector2 operator[](std::size_t i) const
    {
        return p[i];
    }
};

struct Rect2D
{
    Vector2 pos;
    Vector2 extent;
};

struct Rect2DInt
{
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t extent_x;
    std::uint32_t extent_y;
};

struct State
{
    std::vector<Vector4> image; 
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t offset_x;
    std::uint32_t offset_y;
    float width_f;
    float height_f;
    float offset_x_f;
    float offset_y_f;
    float aspect_ratio; // height / width
};

struct TriangleRasterizerState
{
    Matrix2 inverse_barycentric; // Multiply by this, the vector [x - x_1, y - y_1], where x and y are the current point's X and Y coords, to get the lambda_2 and lambda_3 barys, and hence lambda_1 via 1.0f - lambda_2 - lambda_3
    float edge_01[3]; // The coefficients of the equation of the line for the edge line spanning from p0 to p1 in screen coords
    float edge_12[3]; // The coefficients of the equation of the line for the edge line spanning from p1 to p2 in screen coords
    float edge_20[3]; // The coefficients of the equation of the line for the edge line spanning from p2 to p0 in screen coords
    Triangle t; // p0, p1, p2 of the triangle, in screen coordinates, for now Z has been divided by W also, and converted to the [0, 1] range, via 0.5 * z + 0.5
    Rect2D work_rect; // Work rect in actual continuous screen space coordinates
    Rect2DInt work_rect_int; // For actual looping
};

void rasterizer_prepare(const Triangle &t, TriangleRasterizerState &raster_state, State *state)
{
    // Prepare the triangle

    Triangle t_copy = t;
    float w_0 = t_copy[0].w;
    float w_1 = t_copy[1].w;
    float w_2 = t_copy[2].w;

    // Perspective divide OFC
    t_copy[0] *= (1.0f / t_copy[0].w);
    t_copy[1] *= (1.0f / t_copy[1].w);
    t_copy[2] *= (1.0f / t_copy[2].w);

    t_copy[0] *= 0.5f;
    t_copy[1] *= 0.5f;
    t_copy[2] *= 0.5f;

    // Mmm, Yummy shitcode
    t_copy[0].x += 0.5f;
    t_copy[0].y += 0.5f;
    t_copy[0].z += 0.5f;
    
    t_copy[1].x += 0.5f;
    t_copy[1].y += 0.5f;
    t_copy[1].z += 0.5f;

    t_copy[2].x += 0.5f;
    t_copy[2].y += 0.5f;
    t_copy[2].z += 0.5f;

    // Now we're in [0, 1]

    // Copy the W, better said the Z, it'll serve us later for projection correction of the barycentrics
    t_copy[0].w = w_0; 
    t_copy[1].w = w_1; 
    t_copy[2].w = w_2;


    // Maybe saves on precision? Answer: YESSSSS; A LOTTT, BECAUSE PRECISION DROPS AS FAST AS HELL IN FLOATS,
    // SO THIS DIVISION BY width IN THE EQUATIONS HELPS IT A LOT, MORE OVER WE'RE WORKING WITH [0, 1] POSITIONS HENCE DELTAS ARE MUCH MUCH SMALLER
    // CRAZY ASS OPTIMIZATION, GOOD JOB MYSELF

    if(state->width > state->height) /* Choose the bigger one and remove it, we want to save as much as possible */
    {
        // Edge 01
        float delta_y01 = state->aspect_ratio * (t_copy[0].y - t_copy[1].y);
        float delta_x01 = t_copy[1].x - t_copy[0].x;
        float det01 = state->height_f * (t_copy[1].y * t_copy[0].x - t_copy[1].x * t_copy[0].y) - (state->offset_y_f * delta_x01 + state->offset_x_f * delta_y01);

        // Edge 12
        float delta_y12 = state->aspect_ratio * (t_copy[1].y - t_copy[2].y);
        float delta_x12 = t_copy[2].x - t_copy[1].x;
        float det12 = state->height_f * (t_copy[2].y * t_copy[1].x - t_copy[2].x * t_copy[1].y) - (state->offset_y_f * delta_x12 + state->offset_x_f * delta_y12);

        // Edge 20
        float delta_y20 = state->aspect_ratio * (t_copy[2].y - t_copy[0].y);
        float delta_x20 = t_copy[0].x - t_copy[2].x;
        float det20 = state->height_f * (t_copy[0].y * t_copy[2].x - t_copy[0].x * t_copy[2].y) - (state->offset_y_f * delta_x20 + state->offset_x_f * delta_y20);
    
        raster_state.edge_01[0] = delta_x01;
        raster_state.edge_01[1] = delta_y01;
        raster_state.edge_01[2] = det01;

        raster_state.edge_12[0] = delta_x12;
        raster_state.edge_12[1] = delta_y12;
        raster_state.edge_12[2] = det12;
        
        raster_state.edge_20[0] = delta_x20;
        raster_state.edge_20[1] = delta_y20;
        raster_state.edge_20[2] = det20;
    }
    else
    {
        // Edge 01
        float delta_y01 = (1.0f / state->aspect_ratio) * (t_copy[0].y - t_copy[1].y);
        float delta_x01 = t_copy[1].x - t_copy[0].x;
        float det01 = state->width_f * (t_copy[1].y * t_copy[0].x - t_copy[1].x * t_copy[0].y) - ((1.0f / state->aspect_ratio) * state->offset_y_f * delta_x01 + state->offset_x_f * (t_copy[0].y - t_copy[1].y));
        
        // Edge 12
        float delta_y12 = (1.0f / state->aspect_ratio) * (t_copy[1].y - t_copy[2].y);
        float delta_x12 = t_copy[2].x - t_copy[1].x;
        float det12 = state->width_f * (t_copy[2].y * t_copy[1].x - t_copy[2].x * t_copy[1].y) - ((1.0f / state->aspect_ratio) * state->offset_y_f * delta_x12 + state->offset_x_f * (t_copy[1].y - t_copy[2].y));

        // Edge 20
        float delta_y20 = (1.0f / state->aspect_ratio) * (t_copy[2].y - t_copy[0].y);
        float delta_x20 = t_copy[0].x - t_copy[2].x;
        float det20 = state->width_f * (t_copy[0].y * t_copy[2].x - t_copy[0].x * t_copy[2].y) - ((1.0f / state->aspect_ratio) * state->offset_y_f * delta_x20 + state->offset_x_f * (t_copy[2].y - t_copy[0].y));
    
        raster_state.edge_01[0] = delta_x01;
        raster_state.edge_01[1] = delta_y01;
        raster_state.edge_01[2] = det01;

        raster_state.edge_12[0] = delta_x12;
        raster_state.edge_12[1] = delta_y12;
        raster_state.edge_12[2] = det12;
        
        raster_state.edge_20[0] = delta_x20;
        raster_state.edge_20[1] = delta_y20;
        raster_state.edge_20[2] = det20;
    }

    // We also need to prepare this for the barycentric coordinates, here also i guess for better precision, do it before the screen space transform
    // Because we mostly only use differences, the before and after doesn't even change the whole lot, besides the factors of (1 / width) and (1 / height) in the two columns
    float inv_width = 1.0f / (state->width_f);
    float inv_height = 1.0f / (state->height_f);
    
    float inv_det = 1.0f / ((t_copy[1].x - t_copy[0].x) * (t_copy[2].y - t_copy[0].y) + (t_copy[0].x - t_copy[2].x) * (t_copy[1].y - t_copy[0].y));
    raster_state.inverse_barycentric = Matrix2 (inv_det * inv_width * (t_copy[2].y - t_copy[0].y), inv_det * inv_height * (t_copy[0].x - t_copy[2].x),
                                                inv_det * inv_width * (t_copy[0].y - t_copy[1].y), inv_det * inv_height * (t_copy[1].x - t_copy[0].x));


    // Now pass into the screen space
    t_copy[0].x *= state->width_f;
    t_copy[1].x *= state->width_f;
    t_copy[2].x *= state->width_f;

    t_copy[0].y *= state->height_f;
    t_copy[1].y *= state->height_f;
    t_copy[2].y *= state->height_f;

    t_copy[0].x += state->offset_x_f;
    t_copy[1].x += state->offset_x_f;
    t_copy[2].x += state->offset_x_f;

    t_copy[0].y += state->offset_y_f;
    t_copy[1].y += state->offset_y_f;
    t_copy[2].y += state->offset_y_f;

    // Of course we won't work the whole screen at least bound ourselves to the work rect, so this is very easy reject
    Rect2D work_rect{};
    work_rect.pos.x = std::clamp(std::min(std::min(t_copy[0].x, t_copy[1].x), t_copy[2].x), 0.0f, state->width_f);
    work_rect.pos.y = std::clamp(std::min(std::min(t_copy[0].y, t_copy[1].y), t_copy[2].y), 0.0f, state->height_f);
    work_rect.extent.x = std::clamp(std::max(std::max(t_copy[0].x, t_copy[1].x), t_copy[2].x), 0.0f, state->width_f);// - work_rect.pos.x;
    work_rect.extent.y = std::clamp(std::max(std::max(t_copy[0].y, t_copy[1].y), t_copy[2].y), 0.0f, state->height_f);// - work_rect.pos.y;

    Rect2DInt work_rect_int{};
    work_rect_int.pos_x = static_cast<std::uint32_t>(std::floor(work_rect.pos.x)); // Be generous, it's ok it's not that much work anyway, one pixel more at most I guess
    work_rect_int.pos_y = static_cast<std::uint32_t>(std::floor(work_rect.pos.y));
    work_rect_int.extent_x = static_cast<std::uint32_t>(std::ceil(work_rect.extent.x)) - work_rect_int.pos_x; // Be generous, it's ok it's not that much work anyway, one pixel more at most I guess
    work_rect_int.extent_y = static_cast<std::uint32_t>(std::ceil(work_rect.extent.y)) - work_rect_int.pos_y;

    // Update the floating point work rect
    work_rect.extent.x -= work_rect.pos.x; 
    work_rect.extent.y -= work_rect.pos.y;

    raster_state.work_rect = work_rect;
    raster_state.work_rect_int = work_rect_int;
    raster_state.t = t_copy;

    // Hey, also did you know that clipping isn't a thing when you're using the line functions to discard fragments, in conjunction with the work rect defined?
    // So yeah no clipping today motherfuckers, a rasterizer is easier to build than ever
}

void rasterizer_per_pixel_group(const std::array<Vector2, 4u> &pixels, TriangleRasterizerState &raster_state, State *state)
{
    Vector2 sample0offset = {.x = 0.5f, .y = 0.5f};
    
    // In future: This sample subposition moving should be done in the rasterizer_per_sample thing, but that's far in the future
    Vector2 pixel00sample0 = pixels[0] + sample0offset;
    Vector2 pixel10sample0 = pixels[1] + sample0offset;
    Vector2 pixel01sample0 = pixels[2] + sample0offset;
    Vector2 pixel11sample0 = pixels[3] + sample0offset;

    float E01 = raster_state.edge_01[0] * pixel00sample0.y + raster_state.edge_01[1] * pixel00sample0.x + raster_state.edge_01[2];
    float E12 = raster_state.edge_12[0] * pixel00sample0.y + raster_state.edge_12[1] * pixel00sample0.x + raster_state.edge_12[2];
    float E20 = raster_state.edge_20[0] * pixel00sample0.y + raster_state.edge_20[1] * pixel00sample0.x + raster_state.edge_20[2];

    // TEST
    state->image[state->width * static_cast<std::uint32_t>(std::floor(pixel00sample0.y)) + static_cast<std::uint32_t>(std::floor(pixel00sample0.x))] = Vector4{.x = 1.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    state->image[state->width * static_cast<std::uint32_t>(std::floor(pixel10sample0.y)) + static_cast<std::uint32_t>(std::floor(pixel10sample0.x))] = Vector4{.x = 1.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    state->image[state->width * static_cast<std::uint32_t>(std::floor(pixel01sample0.y)) + static_cast<std::uint32_t>(std::floor(pixel01sample0.x))] = Vector4{.x = 1.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    state->image[state->width * static_cast<std::uint32_t>(std::floor(pixel11sample0.y)) + static_cast<std::uint32_t>(std::floor(pixel11sample0.x))] = Vector4{.x = 1.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    

    // Start rejection
    // Check if the pixel00 passes, do work for it if does
    if(E01 >= 0.0f && E12 >= 0.0f && E20 >= 0.0f)
    {
        Vector2 offsets = Vector2{.x = pixel00sample0.x - raster_state.t[0].x, .y = pixel00sample0.y - raster_state.t[0].y};
        Vector2 lambda23 = raster_state.inverse_barycentric * offsets;

        float lambda1 = 1.0f - lambda23.x - lambda23.y;
        float lambda2 = lambda23.x;
        float lambda3 = lambda23.y;

        float l1w = lambda1 / raster_state.t[0].w;
        float l2w = lambda2 / raster_state.t[1].w;
        float l3w = lambda3 / raster_state.t[2].w;

        float inv_w = l1w + l2w + l3w;
        float w = 1.0f / inv_w;

        float world_lambda1 = l1w * w;
        float world_lambda2 = l2w * w;
        float world_lambda3 = l3w * w;

        // TEST SECTION
        state->image[state->width * static_cast<std::uint32_t>(std::floor(pixel00sample0.y)) + static_cast<std::uint32_t>(std::floor(pixel00sample0.x))] = Vector4{.x = lambda1, .y = lambda2, .z = lambda3, .w = 1.0f};
    }

    // Check if the pixel10 passes, do work for it if does
    if((E01 + raster_state.edge_01[1]) >= 0.0f && (E12 + raster_state.edge_12[1]) >= 0.0f && (E20 + raster_state.edge_20[1]) >= 0.0f)
    {
        Vector2 offsets = Vector2{.x = pixel10sample0.x - raster_state.t[0].x, .y = pixel10sample0.y - raster_state.t[0].y};
        Vector2 lambda23 = raster_state.inverse_barycentric * offsets;

        float lambda1 = 1.0f - lambda23.x - lambda23.y;
        float lambda2 = lambda23.x;
        float lambda3 = lambda23.y;

        // TEST SECTION
        state->image[state->width * static_cast<std::uint32_t>(std::floor(pixel10sample0.y)) + static_cast<std::uint32_t>(std::floor(pixel10sample0.x))] = Vector4{.x = lambda1, .y = lambda2, .z = lambda3, .w = 1.0f};
    }

    // Check if the pixel01 passes, do work for it if does
    if((E01 + raster_state.edge_01[0]) >= 0.0f && (E12 + raster_state.edge_12[0]) >= 0.0f && (E20 + raster_state.edge_20[0]) >= 0.0f)
    {
        Vector2 offsets = Vector2{.x = pixel01sample0.x - raster_state.t[0].x, .y = pixel01sample0.y - raster_state.t[0].y};
        Vector2 lambda23 = raster_state.inverse_barycentric * offsets;
    
        float lambda1 = 1.0f - lambda23.x - lambda23.y;
        float lambda2 = lambda23.x;
        float lambda3 = lambda23.y;

        // TEST SECTION
        state->image[state->width * static_cast<std::uint32_t>(std::floor(pixel01sample0.y)) + static_cast<std::uint32_t>(std::floor(pixel01sample0.x))] = Vector4{.x = lambda1, .y = lambda2, .z = lambda3, .w = 1.0f};
    }

    // Check if the pixel11 passes, do work for it if does
    if((E01 + raster_state.edge_01[0] + raster_state.edge_01[1]) >= 0.0f &&
       (E12 + raster_state.edge_12[0] + raster_state.edge_12[1]) >= 0.0f &&
       (E20 + raster_state.edge_20[0] + raster_state.edge_20[1]) >= 0.0f)
    {
        Vector2 offsets = Vector2{.x = pixel11sample0.x - raster_state.t[0].x, .y = pixel11sample0.y - raster_state.t[0].y};
        Vector2 lambda23 = raster_state.inverse_barycentric * offsets;
    
        float lambda1 = 1.0f - lambda23.x - lambda23.y;
        float lambda2 = lambda23.x;
        float lambda3 = lambda23.y;

        // TEST SECTION
        state->image[state->width * static_cast<std::uint32_t>(std::floor(pixel11sample0.y)) + static_cast<std::uint32_t>(std::floor(pixel11sample0.x))] = Vector4{.x = lambda1, .y = lambda2, .z = lambda3, .w = 1.0f};
    }
}

void rasterizer_work(TriangleRasterizerState &raster_state, State *state)
{
    bool shifted_pos_x = false;
    bool shifted_pos_y = false;
    
    // It's a convention that we'll use is that we work in 2x2 pixel groups, just because we can access derivatives this way
    if(!(raster_state.work_rect_int.extent_x % 2))
    {
        if(raster_state.work_rect_int.extent_x + raster_state.work_rect_int.pos_x >= state->width) // If we overflow, then just expand in the other direction
        {
            if(raster_state.work_rect_int.pos_x != 0)
            {
                shifted_pos_x = true;
                raster_state.work_rect_int.pos_x--; // It's ok, we'll fast rejection anyway, maybe :)
            }
            else
            {
                std::cout << "Width is not 0 mod 2!!\n";
            }
        }
        else
        {
            raster_state.work_rect_int.extent_x++; // It's ok, we'll fast rejection anyway, maybe :)
        }
    }

    if(!(raster_state.work_rect_int.extent_y % 2))
    {
        if(raster_state.work_rect_int.extent_y + raster_state.work_rect_int.pos_y >= state->height) // If we overflow, then just expand in the other direction
        {
            if(raster_state.work_rect_int.pos_y != 0)
            {
                shifted_pos_y = true;
                raster_state.work_rect_int.pos_y--; // It's ok, we'll fast rejection anyway, maybe :)
            }
            else
            {
                std::cout << "Height is not 0 mod 2!!\n";
            }
        }
        else
        {
            raster_state.work_rect_int.extent_y++; // It's ok, we'll fast rejection anyway, maybe :)
        }
    }

    /** In the case that we moved the position, we gotta counter-act by adding one to the extent, because we start at a lower position, to still cover everything we want, if you were to imagine, this counter-act leaves the
     *  work rectangle looking like the original one, just with extra column (for X) or extra row (for Y) added so it's length is 0 mod 2, which is exactly what we wanted
    */


    /**
     * 
     *  As for how we move our indices, that makes our image space look like:
     *  (0, height - 1), (1, height - 1), ..., (width - 1, height - 1)
     *  (0, height - 2), (1, height - 2), ..., (width - 1, height - 2)
     *  ...
     *  (0, 0), (1, 0), ..., (width - 1, 0)
     * 
     *  But what SDL and many other image formats expect, the space to be is:
     *  (0, 0), ..., (width - 1, 0)
     *  ...
     *  (0, height - 2), (1, height - 2), ..., (width - 1, height - 2)
     *  (0, height - 1), (1, height - 1), ..., (width - 1, height - 1)
     *  
     *  That is flipped, hence we do everything in our space, and maybe later just flip it if necessary
     */
    for(auto j = 0; j < raster_state.work_rect_int.extent_y + (shifted_pos_y ? 1u : 0u); j += 2)
    {
        for(auto i = 0; i < raster_state.work_rect_int.extent_x + (shifted_pos_x ? 1u : 0u); i += 2)
        {
            // First index: Offset in X direction, Second index: Offset in Y direction in the pixel## setup
            Vector2 pixel00 = Vector2{.x = static_cast<float>(raster_state.work_rect_int.pos_x + i),       .y = static_cast<float>(raster_state.work_rect_int.pos_y + j)};
            Vector2 pixel10 = Vector2{.x = static_cast<float>(raster_state.work_rect_int.pos_x + (i + 1)), .y = static_cast<float>(raster_state.work_rect_int.pos_y + j)};
            Vector2 pixel01 = Vector2{.x = static_cast<float>(raster_state.work_rect_int.pos_x + i),       .y = static_cast<float>(raster_state.work_rect_int.pos_y + (j + 1))};
            Vector2 pixel11 = Vector2{.x = static_cast<float>(raster_state.work_rect_int.pos_x + (i + 1)), .y = static_cast<float>(raster_state.work_rect_int.pos_y + (j + 1))};

            rasterizer_per_pixel_group({pixel00, pixel10, pixel01, pixel11}, raster_state, state);
        }
    }
}

int main()
{
    static constexpr auto width = 1024u;
    static constexpr auto height = 768u;
    bool running = true;

    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr;
    if(SDL_CreateWindowAndRenderer(width, height, SDL_WINDOW_SHOWN, &window, &renderer))
    {
        std::cout << "SDL error: " << SDL_GetError() << '\n';
    }

    SDL_Texture *screen_tex = nullptr;    
    screen_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, width, height);

    std::vector<Vector4> final_image;
    State global_state;
    global_state.width = width; 
    global_state.height = height;
    global_state.width_f = static_cast<float>(global_state.width);
    global_state.height_f = static_cast<float>(global_state.height);
    global_state.offset_x = 0u;
    global_state.offset_y = 0u;
    global_state.offset_x_f = static_cast<float>(global_state.offset_x);
    global_state.offset_y_f = static_cast<float>(global_state.offset_y);
    global_state.aspect_ratio = global_state.height_f / global_state.width_f;
    global_state.image.reserve(width * height);

    for(auto j = 0u; j < height; j++)
    {
        for(auto i = 0u; i < width; i++)
        {
            global_state.image[width * j + i] = Vector4{.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
        }
    }

    TriangleRasterizerState tri_state{};

    Triangle t{};
    t[0].x = -0.5f;
    t[0].y = -0.5f;
    t[0].z = 0.0f;
    t[0].w = 1.0f;

    t[1].x = 0.5f;
    t[1].y = -0.5f;
    t[1].z = 0.0f;
    t[1].w = 1.0f;
    
    t[2].x = 0.0f;
    t[2].y = 0.5f;
    t[2].z = 0.0f;
    t[2].w = 1.0f;

    rasterizer_prepare(t, tri_state, &global_state);
    rasterizer_work(tri_state, &global_state);

    for(auto j = 0u; j < height; j++)
    {
        for(auto i = 0u; i < width; i++)
        {
            auto flipped_j = (height - 1) - j;
            Vector4 &final_color = global_state.image[j * width + i];
            std::uint32_t color = (static_cast<std::uint8_t>(std::floor(255.0f * final_color.x))) |
                     (static_cast<std::uint8_t>(std::floor(255.0f * final_color.y)) << 8) |
                     (static_cast<std::uint8_t>(std::floor(255.0f * final_color.z)) << 16) |
                     (static_cast<std::uint8_t>(std::floor(255.0f * final_color.w)) << 24);
            image[flipped_j * width + i] = color;
        }
    }


    while(running)
    {
        SDL_Event e;
        while(SDL_PollEvent(&e))
        {
            if(e.key.keysym.sym == SDLK_ESCAPE)
            {
                running = false;
                break;
            }
            else if(e.type == SDL_QUIT)
            {
                running = false;
                break;
            }
        }   

        void *data = nullptr;
        std::int32_t pitch = 0;
        SDL_LockTexture(screen_tex, nullptr, &data, &pitch);
        std::memcpy(data, &image, sizeof(std::uint32_t) * width * height);
        SDL_UnlockTexture(screen_tex);
        SDL_RenderCopy(renderer, screen_tex, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    }

    // Now NDC
    Triangle2D screen_t{}; // Z here is discarded, in the sense, that is not used, here that is, somewhere later for sure (depth testing foreshadowing)
    screen_t[0].x = (t[0].x / t[0].w) * 0.5f + 0.5f;
    screen_t[0].y = (t[0].y / t[0].w) * 0.5f + 0.5f;
    
    screen_t[1].x = (t[1].x / t[1].w) * 0.5f + 0.5f;
    screen_t[1].y = (t[1].y / t[1].w) * 0.5f + 0.5f;
    
    screen_t[2].x = (t[2].x / t[2].w) * 0.5f + 0.5f;
    screen_t[2].y = (t[2].y / t[2].w) * 0.5f + 0.5f;

    /*
    // Pick a convention triangle is traversed cyclically p0 -> p1 -> p2 -> p0 edgewise, and we rotate the edge vectors counterclockwise
    Vector2 edge_01 = Vector2{.x = screen_t[1].x - screen_t[0].x, .y = screen_t[1].y - screen_t[0].y};
    Vector2 edge_12 = Vector2{.x = screen_t[2].x - screen_t[1].x, .y = screen_t[2].y - screen_t[1].y};
    Vector2 edge_20 = Vector2{.x = screen_t[0].x - screen_t[2].x, .y = screen_t[0].y - screen_t[2].y};

    // Compute edge normals for the edge functions of the 01 edge/line, 12 edge/line and 20 edge/line
    Vector2 normal01 = Vector2{.x = -edge_01.y, .y = edge_01.x};
    Vector2 normal12 = Vector2{.x = -edge_12.y, .y = edge_12.x};
    Vector2 normal20 = Vector2{.x = -edge_20.y, .y = edge_20.x};
    */

    float aspect_ratio = static_cast<float>(height) / static_cast<float>(width);

    // Maybe saves on precision?
    float delta_y01 = aspect_ratio * (screen_t[0].y - screen_t[1].y);
    float delta_x01 = screen_t[1].x - screen_t[0].x;
    float det01 = static_cast<float>(height) * (screen_t[1].y * screen_t[0].x - screen_t[1].x * screen_t[0].y);

    float delta_y12 = aspect_ratio * (screen_t[1].y - screen_t[2].y);
    float delta_x12 = screen_t[2].x - screen_t[1].x;
    float det12 = static_cast<float>(height) * (screen_t[2].y * screen_t[1].x - screen_t[2].x * screen_t[1].y);

    float delta_y20 = aspect_ratio * (screen_t[2].y - screen_t[0].y);
    float delta_x20 = screen_t[0].x - screen_t[2].x;
    float det20 = static_cast<float>(height) * (screen_t[0].y * screen_t[2].x - screen_t[0].x * screen_t[2].y);

    std::cout << "Delta Y0: " << delta_y01 << '\n';
    std::cout << "Delta Y1: " << delta_y12 << '\n';
    std::cout << "Delta Y2: " << delta_y20 << '\n';

    std::cout << "Delta X0: " << delta_x01 << '\n';
    std::cout << "Delta X1: " << delta_x12 << '\n';
    std::cout << "Delta X2: " << delta_x20 << '\n';

    std::cout << "Det 0: " << det01 << '\n';
    std::cout << "Det 1: " << det12 << '\n';
    std::cout << "Det 2: " << det20 << '\n';

    // Compute the Barycentric coords prerequisites
    float inv_det = 1.0f / ((screen_t[1].x - screen_t[0].x) * (screen_t[2].y - screen_t[0].y) + (screen_t[0].x - screen_t[2].x) * (screen_t[1].y - screen_t[0].y));
    Vector2 row1{.x = (screen_t[2].y - screen_t[0].y) / static_cast<float>(width), .y = (screen_t[0].x - screen_t[2].x) / static_cast<float>(height)}; // Dot with to get the lambda_2 component
    Vector2 row2{.x = (screen_t[0].y - screen_t[1].y) / static_cast<float>(width), .y = (screen_t[1].x - screen_t[0].x) / static_cast<float>(height)}; // Dot with to get the lambda_3 component


    screen_t[0].x *= static_cast<float>(width);
    screen_t[1].x *= static_cast<float>(width);
    screen_t[2].x *= static_cast<float>(width);

    screen_t[0].y *= static_cast<float>(height);
    screen_t[1].y *= static_cast<float>(height);
    screen_t[2].y *= static_cast<float>(height);

//    std::cout << "Normal01:\n"
//              << "X: " << normal01.x << '\n'
//              << "Y: " << normal01.y << '\n'
//              << "\n";
//    std::cout << "Normal12:\n"
//              << "X: " << normal12.x << '\n'
//              << "Y: " << normal12.y << '\n'
//              << "\n";
//    std::cout << "Normal20:\n"
//              << "X: " << normal20.x << '\n'
//              << "Y: " << normal20.y << '\n'
//              << "\n";
//
//    std::terminate();



    // Now we construct a rect for which we actually will run
    Rect2D work_rect{};
    work_rect.pos.x = std::clamp(std::min(std::min(screen_t[0].x, screen_t[1].x), screen_t[2].x), 0.0f, static_cast<float>(width));
    work_rect.pos.y = std::clamp(std::min(std::min(screen_t[0].y, screen_t[1].y), screen_t[2].y), 0.0f, static_cast<float>(height));
    work_rect.extent.x = std::clamp(std::max(std::max(screen_t[0].x, screen_t[1].x), screen_t[2].x), 0.0f, static_cast<float>(width)) - work_rect.pos.x;
    work_rect.extent.y = std::clamp(std::max(std::max(screen_t[0].y, screen_t[1].y), screen_t[2].y), 0.0f, static_cast<float>(height)) - work_rect.pos.y;
    
    // Now we gotta rasterize, we'll do similar to the gpu's and actually do it in 2x2 groups, because of the derivatives
    if(!(!(width % 2) || !(height % 2)))
    {
        throw std::runtime_error("Impossible to split the screen into 2x2 pixel squares");
    }

    float min_x = work_rect.pos.x;
    float max_x = work_rect.pos.x + work_rect.extent.x;
    float min_y = work_rect.pos.y;
    float max_y = work_rect.pos.y + work_rect.extent.y;

    static constexpr float epsilon = 0.0f; // Extrude lines factor 

    // For now one sampled, and the sample is the center of the pixel, so (0.5, 0.5)
    for(auto j = 0u; j < height; j += 2)
    {
        for(auto i = 0u; i < width; i += 2)
        {
            // First index (0 or 1) means X coordinate, and the second index (0 or 1) means Y coordinate (positive down btw)
            std::uint32_t &pixel00 = image[width * j + i]; // Row major
            std::uint32_t &pixel01 = image[width * (j + 1) + i]; // Row major
            std::uint32_t &pixel10 = image[width * j + (i + 1)]; // Row major
            std::uint32_t &pixel11 = image[width * (j + 1) + (i + 1)]; // Row major
            

            float r = 1.0f;
            float g = 1.0f;
            float b = 1.0f;
            float a = 1.0f;

            Vector2 pixel00sample = Vector2{.x = static_cast<float>(i) + 0.5f, .y = static_cast<float>(height - (j)) - 0.5f}; /** Because we flip the Y coord, we gotta subtract the 0.5 not add */
            Vector2 pixel01sample = Vector2{.x = static_cast<float>(i) + 0.5f, .y = static_cast<float>(height - (j + 1)) - 0.5f};
            Vector2 pixel10sample = Vector2{.x = static_cast<float>(i + 1) + 0.5f, .y = static_cast<float>(height - (j)) - 0.5f};
            Vector2 pixel11sample = Vector2{.x = static_cast<float>(i + 1) + 0.5f, .y = static_cast<float>(height - (j + 1)) - 0.5f};

            // Compute the line functions of x and y
            float E01 = delta_x01 * pixel00sample.y + delta_y01 * pixel00sample.x + det01;
            float E12 = delta_x12 * pixel00sample.y + delta_y12 * pixel00sample.x + det12;
            float E20 = delta_x20 * pixel00sample.y + delta_y20 * pixel00sample.x + det20;

            if((min_x <= pixel00sample.x) && (pixel00sample.x <= max_x) && (min_y <= pixel00sample.y) && (pixel00sample.y <= max_y))
            {
                r = 1.0f;
                g = b =  0.0f;
                g = b = (E01 >= epsilon && E12 >= epsilon && E20 >= epsilon) ? 1.0f : 0.0f;

                if(E01 >= epsilon && E12 >= epsilon && E20 >= epsilon)
                {
                    Vector2 offsets{.x = pixel00sample.x - screen_t[0].x, .y = pixel00sample.y - screen_t[0].y};
                    float lambda_2 = inv_det * Vector2::dot(offsets, row1);
                    float lambda_3 = inv_det * Vector2::dot(offsets, row2);
                    float lambda_1 = 1.0f - lambda_2 - lambda_3;

                    // We have the relation ship that lambda_i' / w_i = lambda_i / w, where w = lambda_1 * w_1 + lambda_2 * w_2 + lambda_3 * w_3 (interpolated Z if Z was copied into W at projection stage)
                    float l1w = lambda_1 / t[0].w;
                    float l2w = lambda_2 / t[1].w;
                    float l3w = lambda_3 / t[2].w;

                    float w = 1.0f / (l1w + l2w + l3w);

                    // These are for the triangle before projection
                    float world_lambda_1 = lambda_1 * w / t[0].w;
                    float world_lambda_2 = lambda_2 * w / t[1].w;
                    float world_lambda_3 = lambda_3 * w / t[2].w;

                    r = world_lambda_1;
                    g = world_lambda_2;
                    b = world_lambda_3;
                }

                pixel00 = ((static_cast<std::uint8_t>(std::floor(255.0f * r))) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * g)) << 8) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * b)) << 16) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * a)) << 24));    
            }

            if((min_x <= pixel01sample.x) && (pixel01sample.x <= max_x) && (min_y <= pixel01sample.y) && (pixel01sample.y <= max_y))
            {
                /** IMPORTANT: Because we flip Y coordinate, instead of going up we go down, yeah sounds weird, but it's how it's done,
                 * because of the j |-> 1920 - j, hence j + 1 |-> 1920 - (j + 1) = (1920 - j) - 1, same happens for the 0.5 in the sample position computation */
                r = 1.0f;
                g = b =  0.0f;
                g = b = (((E01 - delta_x01) >= epsilon) && ((E12 - delta_x12) >= epsilon) && ((E20 - delta_x20) >= epsilon)) ? 1.0f : 0.0f;

                if(((E01 - delta_x01) >= epsilon) && ((E12 - delta_x12) >= epsilon) && ((E20 - delta_x20) >= epsilon))
                {
                    Vector2 offsets{.x = pixel01sample.x - screen_t[0].x, .y = pixel01sample.y - screen_t[0].y};
                    float lambda_2 = inv_det * Vector2::dot(offsets, row1);
                    float lambda_3 = inv_det * Vector2::dot(offsets, row2);
                    float lambda_1 = 1.0f - lambda_2 - lambda_3;

                    r = lambda_1;
                    g = lambda_2;
                    b = lambda_3;   
                }

                pixel01 = ((static_cast<std::uint8_t>(std::floor(255.0f * r))) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * g)) << 8) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * b)) << 16) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * a)) << 24));
            }
            
            if((min_x <= pixel10sample.x) && (pixel10sample.x <= max_x) && (min_y <= pixel10sample.y) && (pixel10sample.y <= max_y))
            {
                r = 1.0f;
                g = b =  0.0f;
                g = b = (((E01 + delta_y01) >= epsilon) && ((E12 + delta_y12) >= epsilon) && ((E20 + delta_y20) >= epsilon)) ? 1.0f : 0.0f;

                if(((E01 + delta_y01) >= epsilon) && ((E12 + delta_y12) >= epsilon) && ((E20 + delta_y20) >= epsilon))
                {
                    Vector2 offsets{.x = pixel10sample.x - screen_t[0].x, .y = pixel10sample.y - screen_t[0].y};
                    float lambda_2 = inv_det * Vector2::dot(offsets, row1);
                    float lambda_3 = inv_det * Vector2::dot(offsets, row2);
                    float lambda_1 = 1.0f - lambda_2 - lambda_3;

                    r = lambda_1;
                    g = lambda_2;
                    b = lambda_3;
                }

                pixel10 = ((static_cast<std::uint8_t>(std::floor(255.0f * r))) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * g)) << 8) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * b)) << 16) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * a)) << 24));
            }
            
            if((min_x <= pixel11sample.x) && (pixel11sample.x <= max_x) && (min_y <= pixel11sample.y) && (pixel11sample.y <= max_y))
            {
                r = 1.0f;
                g = b =  0.0f;
                g = b = (((E01 + delta_y01 - delta_x01) >= epsilon) && ((E12 + delta_y12 - delta_x12) >= epsilon) && ((E20 + delta_y20 - delta_x20) >= epsilon)) ? 1.0f : 0.0f;

                if(((E01 + delta_y01 - delta_x01) >= epsilon) && ((E12 + delta_y12 - delta_x12) >= epsilon) && ((E20 + delta_y20 - delta_x20) >= epsilon))
                {
                    Vector2 offsets{.x = pixel11sample.x - screen_t[0].x, .y = pixel11sample.y - screen_t[0].y};
                    float lambda_2 = inv_det * Vector2::dot(offsets, row1);
                    float lambda_3 = inv_det * Vector2::dot(offsets, row2);
                    float lambda_1 = 1.0f - lambda_2 - lambda_3;

                    r = lambda_1;
                    g = lambda_2;
                    b = lambda_3;
                }

                pixel11 = ((static_cast<std::uint8_t>(std::floor(255.0f * r))) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * g)) << 8) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * b)) << 16) |
                         (static_cast<std::uint8_t>(std::floor(255.0f * a)) << 24));
            }
        }
    }

    while(running)
    {
        SDL_Event e;
        while(SDL_PollEvent(&e))
        {
            if(e.key.keysym.sym == SDLK_ESCAPE)
            {
                running = false;
                break;
            }
            else if(e.type == SDL_QUIT)
            {
                running = false;
                break;
            }
        }   

        void *data = nullptr;
        std::int32_t pitch = 0;
        SDL_LockTexture(screen_tex, nullptr, &data, &pitch);
        std::memcpy(data, &image, sizeof(std::uint32_t) * width * height);
        SDL_UnlockTexture(screen_tex);
        SDL_RenderCopy(renderer, screen_tex, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    }

    return 0;
}