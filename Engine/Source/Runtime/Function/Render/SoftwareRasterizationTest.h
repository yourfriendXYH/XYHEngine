#pragma once
#include <Common.h>
#include <Runtime/Core/Math/Matrix4.h>

NAMESPACE_XYH_BEGIN

class WindowSystem;
class RenderResource;

struct TestVertexData
{
	Vector4 position;
	Vector4 normal;
	Vector4 texcoord;
	Vector4 tangent;
};

class SoftwareRasterizationTest
{
public:
	SoftwareRasterizationTest(WindowSystem* windowSystem);
	~SoftwareRasterizationTest();

	void RenderOneFrame(RenderResource* renderResource);

	Vector4 VertexShader(const Vector4& inPosition, const Vector4& inNormal, const Matrix4x4& inModelMatrix, const Matrix4x4& inViewMatrix, const Matrix4x4& inProjectionMatrix);

	void PixelShader(int inX, int inY, const Vector4& normal, const Vector4& texcoord/*, float& outDepth*/);

	void SetPixelColor(int inX, int inY, unsigned char inR, unsigned char inG, unsigned char inB, unsigned char inA);

	void SetVertexCount(unsigned int count);

	void DrawCall();

	void DrawLine(const Vector4& inStart, const Vector4& inEnd, unsigned char inR, unsigned char inG, unsigned char inB);

	void SetDepthValue(unsigned int inX, unsigned int inY, float value);

	float GetDepthValue(unsigned int inX, unsigned int inY);

	void SetPolygonOffset(float slopeScaledBias, float depthBias, float depthBiasClamp = 0.0f);

private:
	Vector4 RasterSample(const std::vector<Vector4>& vertices, const std::vector<unsigned int>& indices, const std::vector<Vector4>& verticesNDC);

	Vector4 RasterSampleTriangle(int inX, int inY, const Vector4& inA, const Vector4& inC, const Vector4& inB);

	void RasterLine(const Vector4& inStart, const Vector4& inEnd, unsigned char inR, unsigned char inG, unsigned char inB);

private:

	Matrix4x4 m_modelMatrix = Matrix4x4::IDENTITY;
	Matrix4x4 m_viewMatrix = Matrix4x4::IDENTITY;
	Matrix4x4 m_projectionMatrix = Matrix4x4::IDENTITY;

	unsigned int m_vertexCount = 3u;
	std::vector<TestVertexData> m_vertices;

	unsigned int m_indexCount = 0;
	std::vector<unsigned int> m_indices;

	int m_tempDegree = 0;

	// Polygon Offset
	float m_slopeScaledDepthBias = 0.0f;
	float m_depthBias = 0.0f;
	float m_depthBiasClamp = 0.0f;
};

NAMESPACE_XYH_END