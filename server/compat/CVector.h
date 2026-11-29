// Portable stand-in used only by the non-Windows server build.
#pragma once
#include <cmath>

class CVector
{
public:
    float x, y, z;

    CVector() : x(0.0f), y(0.0f), z(0.0f) {}
    CVector(float X, float Y, float Z) : x(X), y(Y), z(Z) {}

    float Magnitude() const { return std::sqrt(x * x + y * y + z * z); }
    float Magnitude2D() const { return std::sqrt(x * x + y * y); }

    CVector& operator+=(const CVector& r) { x += r.x; y += r.y; z += r.z; return *this; }
    CVector& operator-=(const CVector& r) { x -= r.x; y -= r.y; z -= r.z; return *this; }
    CVector& operator*=(float m) { x *= m; y *= m; z *= m; return *this; }
};

inline CVector operator+(const CVector& a, const CVector& b) { return CVector(a.x + b.x, a.y + b.y, a.z + b.z); }
inline CVector operator-(const CVector& a, const CVector& b) { return CVector(a.x - b.x, a.y - b.y, a.z - b.z); }
inline CVector operator*(const CVector& a, float m) { return CVector(a.x * m, a.y * m, a.z * m); }
inline CVector operator*(float m, const CVector& a) { return a * m; }

class CVector2D
{
public:
    float x, y;
    CVector2D() : x(0.0f), y(0.0f) {}
    CVector2D(float X, float Y) : x(X), y(Y) {}
};

static_assert(sizeof(CVector) == 0xC);
