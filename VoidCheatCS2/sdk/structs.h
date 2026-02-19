#pragma once
#include <algorithm>
#include <cmath>

struct Vector3 {
  float x, y, z;

  Vector3() : x(0), y(0), z(0) {}
  Vector3(float _x, float _y, float _z) : x(_x), y(_y), z(_z) {}

  Vector3 operator+(const Vector3 &other) const {
    return Vector3(x + other.x, y + other.y, z + other.z);
  }
  Vector3 operator-(const Vector3 &other) const {
    return Vector3(x - other.x, y - other.y, z - other.z);
  }
  Vector3 operator*(float scalar) const {
    return Vector3(x * scalar, y * scalar, z * scalar);
  }
  Vector3 operator/(float scalar) const {
    return Vector3(x / scalar, y / scalar, z / scalar);
  }

  float Length() const { return std::sqrt(x * x + y * y + z * z); }
  float Length2D() const { return std::sqrt(x * x + y * y); }

  float DistTo(const Vector3 &other) const { return (*this - other).Length(); }
};

struct Vector2 {
  float x, y;
};

struct Vector4 {
  float x, y, z, w;
};

// Column-major view matrix as per user description
struct view_matrix_t {
  float matrix[4][4];

  // WorldToScreen
  bool WorldToScreen(const Vector3 &origin, Vector2 &out, int width,
                     int height) const {
    float w = matrix[3][0] * origin.x + matrix[3][1] * origin.y +
              matrix[3][2] * origin.z + matrix[3][3];

    if (w < 0.001f)
      return false;

    float invW = 1.0f / w;
    float x = (matrix[0][0] * origin.x + matrix[0][1] * origin.y +
               matrix[0][2] * origin.z + matrix[0][3]) *
              invW;
    float y = (matrix[1][0] * origin.x + matrix[1][1] * origin.y +
               matrix[1][2] * origin.z + matrix[1][3]) *
              invW;

    float screenX = width / 2.0f;
    float screenY = height / 2.0f;

    // X is inverted in some engines, but let's stick to standard internal logic
    // If it's inverted, x = screenX + (screenX * x) or minus.
    // CS2 might be standard:
    x = screenX + (screenX * x);
    y = screenY - (screenY * y); // Invert Y

    out.x = x;
    out.y = y;

    return true;
  }
};

namespace Math {
constexpr float PI = 3.14159265358979323846f;

inline float Deg2Rad(float deg) { return deg * (PI / 180.f); }
inline float Rad2Deg(float rad) { return rad * (180.f / PI); }

// Normalize angles: Pitch -89 to 89, Yaw -180 to 180
inline void NormalizeAngles(Vector3 &angles) {
  if (angles.x > 89.f)
    angles.x = 89.f;
  if (angles.x < -89.f)
    angles.x = -89.f;

  angles.y = std::fmodf(angles.y + 180.0f, 360.0f);
  if (angles.y < 0)
    angles.y += 360.0f;
  angles.y -= 180.0f;

  angles.z = 0.f; // No roll
}

inline Vector3 CalcAngle(const Vector3 &src, const Vector3 &dst) {
  Vector3 angle;
  Vector3 delta = dst - src;
  float hyp = delta.Length2D();

  angle.y = Rad2Deg(std::atan2(delta.y, delta.x));
  angle.x = -Rad2Deg(std::atan2(delta.z, hyp));
  angle.z = 0.f;

  return angle;
}
} // namespace Math

struct GlobalVars {
  float RealTime;
  int FrameCount;
  float AbsoluteFrameTime;
  float AbsoluteFrameStartTimeStdDev;
  float CurTime;
  float FrameTime;
  int MaxClients;
  int TickCount;
  float IntervalPerTick;
  float InterpolationAmount;
  int SimTicksThisFrame;
  int NetworkProtocol;
  void *SaveData;
  bool Client;
  bool RemoteClient;
};
