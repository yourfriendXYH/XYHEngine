#pragma once
#include <Common.h>
#include <Runtime/Core/Math/Matrix4.h>

NAMESPACE_XYH_BEGIN

class WindowSystem;

class SoftwareRasterizationTest
{
public:
	SoftwareRasterizationTest(WindowSystem* windowSystem);
	~SoftwareRasterizationTest();

	void RenderOneFrame();

	Vector4 VertexShader(const Vector4& inPosition, const Matrix4x4& inModelMatrix, const Matrix4x4& inViewMatrix, const Matrix4x4& inProjectionMatrix);

	void PixelShader(int inX, int inY);

	void SetPixelColor(int inX, int inY, unsigned char inR, unsigned char inG, unsigned char inB, unsigned char inA);

	void SetVertexCount(unsigned int count);

	void DrawCall();

private:
	Vector4 RasterSample(const std::vector<Vector4>& vertices);

	Vector4 RasterSampleTriangle(int inX, int inY, const Vector4& inA, const Vector4& inC, const Vector4& inB);

private:

	Matrix4x4 m_modelMatrix = Matrix4x4::IDENTITY;
	Matrix4x4 m_viewMatrix = Matrix4x4::IDENTITY;
	Matrix4x4 m_projectionMatrix = Matrix4x4::IDENTITY;

	unsigned int m_vertexCount = 3u;
	std::vector<Vector4> m_vertices;
};

NAMESPACE_XYH_END