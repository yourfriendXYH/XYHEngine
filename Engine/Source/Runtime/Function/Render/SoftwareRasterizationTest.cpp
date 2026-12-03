#include "SoftwareRasterizationTest.h"
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstdlib>
#include "WindowSystem.h"
#include "Interface/DX12/D3D12Util.h"
#include "RenderResource.h"

NAMESPACE_XYH_BEGIN
static int gCanvasWidth = 0, gCanvasHeight = 0;
static HDC gWindowCompatibleDC = nullptr;
static HDC gWindowCanvasDC = nullptr;
static unsigned int* gBackgroundColorBuffer = nullptr;
static float* gBackgroundDepthBuffer = nullptr;
static HBITMAP gColorBitmap = nullptr;

StaticMeshComponent gTestMesh;

static std::vector<TestVertexData> gTestVerticesData = {
    TestVertexData{Vector4(-0.5f, -0.5f, 0.0f, 1.0f), Vector4(-0.5f, -0.5f, 0.0f, 1.0f), Vector4(0.0f, 1.0f, 0.0f, 1.0f)},
    TestVertexData{Vector4(0.0f, 0.5f, 0.0f, 1.0f), Vector4(-0.5f, -0.5f, 0.0f, 1.0f), Vector4(0.5f, 0.0f, 0.0f, 1.0f)},
    TestVertexData{Vector4(0.5f, -0.5f, 0.0f, 1.0f), Vector4(-0.5f, -0.5f, 0.0f, 1.0f), Vector4(1.0f, 1.0f, 0.0f, 1.0f)},
    TestVertexData{Vector4(-0.4f, -0.4f, 0.01f, 1.0f), Vector4(-0.5f, -0.5f, 0.0f, 1.0f), Vector4(0.0f, 1.0f, 0.0f, 1.0f)},
    TestVertexData{Vector4(0.0f, 0.4f, 0.01f, 1.0f), Vector4(-0.5f, -0.5f, 0.0f, 1.0f), Vector4(0.5f, 0.0f, 0.0f, 1.0f)},
    TestVertexData{Vector4(0.4f, -0.4f, 0.01f, 1.0f), Vector4(-0.5f, -0.5f, 0.0f, 1.0f), Vector4(1.0f, 1.0f, 0.0f, 1.0f)}
};

SoftwareRasterizationTest::SoftwareRasterizationTest(WindowSystem* windowSystem)
{
    HWND hwnd = windowSystem->GetWin32WindowEx();
    std::array<int, 2> windowSize = windowSystem->GetWindowSize(); // 获取窗口大小
    gCanvasWidth = windowSize[0];
    gCanvasHeight = windowSize[1];
    gWindowCanvasDC = GetDC(hwnd);
    gWindowCompatibleDC = CreateCompatibleDC(gWindowCanvasDC);

    BITMAPINFO	bmpInfor;
    bmpInfor.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmpInfor.bmiHeader.biWidth = windowSize[0];
    bmpInfor.bmiHeader.biHeight = windowSize[1];
    bmpInfor.bmiHeader.biPlanes = 1;
    bmpInfor.bmiHeader.biBitCount = 32;
    bmpInfor.bmiHeader.biCompression = BI_RGB;
    bmpInfor.bmiHeader.biSizeImage = 0;
    bmpInfor.bmiHeader.biXPelsPerMeter = 0;
    bmpInfor.bmiHeader.biYPelsPerMeter = 0;
    bmpInfor.bmiHeader.biClrUsed = 0;
    bmpInfor.bmiHeader.biClrImportant = 0;

    gColorBitmap = CreateDIBSection(gWindowCanvasDC, &bmpInfor, DIB_RGB_COLORS, (void**)&gBackgroundColorBuffer, 0, 0);  // 颜色
    SelectObject(gWindowCompatibleDC, gColorBitmap);
    gBackgroundDepthBuffer = new float[windowSize[0] * windowSize[1]]; // 深度

    m_modelMatrix.makeTrans(0.0f, 0.0f, 2.0f);
    m_modelMatrix = m_modelMatrix.transpose();  // 变为行矩阵

    float aspect = float(windowSize[0]) / float(windowSize[1]);
    // 透视
    //m_projectionMatrix = Math::makePerspectiveMatrixRS(Radian(Degree(60.0f)), aspect, 0.1f, 1000.0f);
    //m_projectionMatrix = m_projectionMatrix.transpose();

    // 正交
    float height = 2.0f;
    m_projectionMatrix = Math::makeOrthographicProjectionMatrixRS(-aspect * height * 0.5f, aspect * height * 0.5f, -height * 0.5f, height * 0.5f, 0.1f, 1000.0f);
    m_projectionMatrix = m_projectionMatrix.transpose();

    gTestMesh.InitFromFile(nullptr, nullptr, "Engine/Resource/niutou.lhsm");


    SetVertexCount(3);
    m_indices.push_back(0);
    m_indices.push_back(1);
    m_indices.push_back(2);
    //m_indices.push_back(3);
    //m_indices.push_back(4);
    //m_indices.push_back(5);
    m_indexCount = 3u;

    //m_vertices.resize(gTestMesh.m_vertexCount); 
    //m_vertexCount = gTestMesh.m_vertexCount;
    //for (size_t i = 0; i < m_vertices.size(); i++)
    //{
    //    m_vertices[i].position = Vector4(gTestMesh.m_vertexData[i].m_position);
    //    m_vertices[i].normal = Vector4(gTestMesh.m_vertexData[i].m_normal);
    //    m_vertices[i].texcoord = Vector4(gTestMesh.m_vertexData[i].m_texcoord);
    //    m_vertices[i].tangent = Vector4(gTestMesh.m_vertexData[i].m_tangent);
    //}

    //auto iter = gTestMesh.m_subMeshData.begin();
    //while (iter != gTestMesh.m_subMeshData.end())
    //{
    //    m_indices.insert(m_indices.end(), iter->second->m_indices.begin(), iter->second->m_indices.end());
    //    m_indexCount += iter->second->m_indexCount;

    //    iter++;
    //}

    SetPolygonOffset(-4, -4);
}


SoftwareRasterizationTest::~SoftwareRasterizationTest()
{
}

void SoftwareRasterizationTest::RenderOneFrame(RenderResource* renderResource)
{
    // clear
    for (size_t y = 0; y < gCanvasHeight; y++)
    {
        for (size_t x = 0; x < gCanvasWidth; x++)
        {
            SetPixelColor(x, y, /*255, 0, 0, */41, 77, 121, 255);
            SetDepthValue(x, y, 1.0);
        }
    }

    //m_viewMatrix = renderResource->m_meshPerframeStorageBufferObject.m_viewMatrix.transpose();
    //m_viewMatrix[1][1] = 1.0f;
    //m_viewMatrix[2][2] = 1.0f;
    m_modelMatrix = Matrix4x4(Vector3(0.f, /*-0.5f*/0.0f, 2.f), Vector3(1.f, 1.f, 1.f), Quaternion(Radian(Degree(static_cast<float>(m_tempDegree))), Vector3(0.0, 1.0, 0.0)));
    m_modelMatrix = m_modelMatrix.transpose();
    m_tempDegree = (m_tempDegree + 1) % 360;

    DrawCall();
    //DrawLine(Vector4(-0.4f, -0.4f, 0.01f, 1.0f), Vector4(0.0f, 0.4f, 0.01f, 1.0f), 0, 255, 0);
    DrawLine(Vector4(0.0f, 0.4f, 0.01f, 1.0f), Vector4(0.0f, -0.4f, 0.01f, 1.0f), 0, 255, 0);
    DrawLine(Vector4(0.0f, 0.4f, 0.01f, 1.0f), Vector4(0.4f, -0.4f, 0.01f, 1.0f), 0, 255, 0);
    DrawLine(Vector4(0.4f, -0.4f, 0.01f, 1.0f), Vector4(-0.4f, -0.4f, 0.01f, 1.0f), 0, 255, 0);

    BitBlt(gWindowCanvasDC, 0, 0, gCanvasWidth, gCanvasHeight, gWindowCompatibleDC, 0, 0, SRCCOPY);
    Sleep(1);
}

Vector4 SoftwareRasterizationTest::VertexShader(const Vector4& inPosition, const Vector4& inNormal, const Matrix4x4& inModelMatrix, const Matrix4x4& inViewMatrix, const Matrix4x4& inProjectionMatrix)
{
    Vector4 positionWS = inPosition * inModelMatrix;
    return positionWS * inViewMatrix * inProjectionMatrix;
}

static unsigned int tempIndex = 0;

void SoftwareRasterizationTest::PixelShader(int inX, int inY, const Vector4& normal, const Vector4& texcoord/*, float& outDepth*/)
{
    unsigned char r = (unsigned char)(texcoord.x * 255);
    unsigned char g = (unsigned char)(texcoord.y * 255);
    unsigned char b = (unsigned char)(texcoord.z * 255);

    //r = tempIndex == 0 ? 255 : 0;
    //g = tempIndex == 1 ? 255 : 0;
    r = 255;
    g = 0;

    SetPixelColor(inX, inY, r, g, 0, 255);
}

void SoftwareRasterizationTest::SetPixelColor(int inX, int inY, unsigned char inR, unsigned char inG, unsigned char inB, unsigned char inA)
{
    unsigned int color = (inA << 24) + (inR << 16) + (inG << 8) + inB;
    int nPixelCount = gCanvasWidth * gCanvasHeight;
    int nPixelIndex = inX + (gCanvasHeight - inY - 1) * gCanvasWidth;
    if (nPixelIndex < nPixelCount)
    {
        gBackgroundColorBuffer[nPixelIndex] = color;
    }
}

void SoftwareRasterizationTest::SetVertexCount(unsigned int count)
{
    m_vertices.resize(count);
    for (size_t i = 0; i < m_vertices.size(); i++)
    {
        m_vertices[i] = gTestVerticesData[i];
    }
    m_vertexCount = count;
}

void SoftwareRasterizationTest::DrawCall()
{
    std::vector<Vector4> verticesWS;    // world space
    verticesWS.resize(m_vertexCount);
    for (size_t i = 0; i < m_vertices.size(); i++)
    {
        verticesWS[i] = VertexShader(m_vertices[i].position, m_vertices[i].normal, m_modelMatrix, m_viewMatrix, m_projectionMatrix);
    }

    for (size_t i = 0; i < verticesWS.size(); i++)  // Perspective Divide
    {
        verticesWS[i] /= verticesWS[i].w;
    }

    std::vector<Vector4> verticesSS;    // screen space
    verticesSS.resize(m_vertexCount);
    for (size_t i = 0; i < m_vertices.size(); i++)
    {
        verticesSS[i] = verticesWS[i];
        verticesSS[i] *= 0.5f;
        verticesSS[i] += Vector4(0.5f, 0.5f, 0.5f, 0.5f);
        verticesSS[i].y = 1.0f - verticesSS[i].y;
        verticesSS[i].x *= (float(gCanvasWidth) - 1.0f);
        verticesSS[i].y *= (float(gCanvasHeight) - 1.0f);
    }

    for (size_t i = 0; i < m_indexCount; i += 3)
    {
        std::vector<Vector4> oneTriangleVerticesSS;
        oneTriangleVerticesSS.push_back(verticesSS[m_indices[i]]);
        oneTriangleVerticesSS.push_back(verticesSS[m_indices[i + 1]]);
        oneTriangleVerticesSS.push_back(verticesSS[m_indices[i + 2]]);

        std::vector<unsigned int> oneTriangleIndices;
        oneTriangleIndices.push_back(m_indices[i]);
        oneTriangleIndices.push_back(m_indices[i + 1]);
        oneTriangleIndices.push_back(m_indices[i + 2]);

        std::vector<Vector4> oneTriangleVerticesNDC;
        oneTriangleVerticesNDC.push_back(verticesWS[m_indices[i]]);
        oneTriangleVerticesNDC.push_back(verticesWS[m_indices[i + 1]]);
        oneTriangleVerticesNDC.push_back(verticesWS[m_indices[i + 2]]);

        RasterSample(oneTriangleVerticesSS, oneTriangleIndices, oneTriangleVerticesNDC);

        tempIndex++;
        tempIndex %= 2;
    }
}

void SoftwareRasterizationTest::DrawLine(const Vector4& inStart, const Vector4& inEnd, unsigned char inR, unsigned char inG, unsigned char inB)
{
    Vector4 screenA = VertexShader(inStart, Vector4::ZERO, m_modelMatrix, m_viewMatrix, m_projectionMatrix);
    Vector4 screenB = VertexShader(inEnd, Vector4::ZERO, m_modelMatrix, m_viewMatrix, m_projectionMatrix);
    screenA /= screenA.w;
    screenB /= screenB.w;

    for (Vector4* v : { &screenA, &screenB })
    {
        v->x = (v->x * 0.5f + 0.5f) * (float(gCanvasWidth) - 1.0f);
        v->y = (1.0f - (v->y * 0.5f + 0.5f)) * (float(gCanvasHeight) - 1.0f);
    }

    RasterLine(screenA, screenB, inR, inG, inB);
}

void SoftwareRasterizationTest::RasterLine(const Vector4& inStart, const Vector4& inEnd, unsigned char inR, unsigned char inG, unsigned char inB)
{
    int x0 = static_cast<int>(inStart.x), y0 = static_cast<int>(inStart.y);
    int x1 = static_cast<int>(inEnd.x), y1 = static_cast<int>(inEnd.y);
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    const bool majorX = dx > -dy;
    const float denom = majorX ? (inEnd.x - inStart.x) : (inEnd.y - inStart.y);

    // 斜率
    const float dz = inEnd.z - inStart.z;
    const float dxs = inEnd.x - inStart.x;
    const float dys = inEnd.y - inStart.y;
    // 坐标跨度不足1 像素时该方向导数无意义(垂直/水平线),置 0 由另一方向承担
    const float dzdx = (fabsf(dxs) >= 1.0f) ? dz / dxs : 0.0f;
    const float dzdy = (fabsf(dys) >= 1.0f) ? dz / dys : 0.0f;
    const float maxDepthSlope = Vector2(fabsf(dzdx), fabsf(dzdy)).length();

    const float r = 1.0f / 16777216.0f; // 2^24
    float depthBias = m_slopeScaledDepthBias * maxDepthSlope + m_depthBias * r;
    if (m_depthBiasClamp > 0.0f)
        depthBias = std::clamp(depthBias, -m_depthBiasClamp, m_depthBiasClamp);

    while (true)
    {
        float t = 0.0f;
        if (denom != 0.0f)
            t = majorX ? (static_cast<float>(x0) - inStart.x) / denom : (static_cast<float>(y0) - inStart.y) / denom;
        float z = inStart.z + (inEnd.z - inStart.z) * t + depthBias;

        if (x0 >= 0 && x0 < gCanvasWidth && y0 >= 0 && y0 < gCanvasHeight && z < GetDepthValue(x0, y0))
        {
            SetPixelColor(x0, y0, inR, inG, inB, 255);
            SetDepthValue(x0, y0, z);
        }

        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void SoftwareRasterizationTest::SetDepthValue(unsigned int inX, unsigned int inY, float value)
{
    int nPixelCount = gCanvasWidth * gCanvasHeight;
    int nPixelIndex = inX + (gCanvasHeight - inY - 1) * gCanvasWidth;
    if (nPixelIndex < nPixelCount)
    {
        gBackgroundDepthBuffer[nPixelIndex] = value;
    }
}

float SoftwareRasterizationTest::GetDepthValue(unsigned int inX, unsigned int inY)
{
    int nPixelCount = gCanvasWidth * gCanvasHeight;
    int nPixelIndex = inX + (gCanvasHeight - inY - 1) * gCanvasWidth;
    if (nPixelIndex < nPixelCount)
    {
        return gBackgroundDepthBuffer[nPixelIndex];
    }
    return 0.0f;
}

void SoftwareRasterizationTest::SetPolygonOffset(float slopeScaledBias, float depthBias, float depthBiasClamp)
{
    m_slopeScaledDepthBias = slopeScaledBias;
    m_depthBias = depthBias;
    m_depthBiasClamp = depthBiasClamp;
}

Vector4 SoftwareRasterizationTest::RasterSample(const std::vector<Vector4>& vertices, const std::vector<unsigned int>& indices, const std::vector<Vector4>& verticesNDC)
{
    Vector4 bounding((float(gCanvasWidth) - 1.0f), 0.0f, (float(gCanvasHeight) - 1.0f), 0.0f);
    for (size_t i = 0; i < 3u; i++)
    {
        bounding.x = std::min(bounding.x, vertices[i].x);
        bounding.y = std::max(bounding.y, vertices[i].x);
        bounding.z = std::min(bounding.z, vertices[i].y);
        bounding.w = std::max(bounding.w, vertices[i].y);
    }

    // 向上和向下取整，保证光栅化包围盒为像素大小
    bounding.x = floorf(bounding.x);
    bounding.y = std::min(ceilf(bounding.y), (float(gCanvasWidth) - 1.0f));
    bounding.z = floorf(bounding.z);
    bounding.w = std::min(ceilf(bounding.w), (float(gCanvasHeight) - 1.0f));

    // 斜率计算
    const float det = (vertices[1].x - vertices[0].x) * (vertices[2].y - vertices[0].y)
        - (vertices[2].x - vertices[0].x) * (vertices[1].y - vertices[0].y);
    if (fabsf(det) < 1e-8f)
        return Vector4();
    const float dzdx = ((verticesNDC[1].z - verticesNDC[0].z) * (vertices[2].y - vertices[0].y)
        - (verticesNDC[2].z - verticesNDC[0].z) * (vertices[1].y - vertices[0].y)) / det;
    const float dzdy = ((vertices[1].x - vertices[0].x) * (verticesNDC[2].z - verticesNDC[0].z)
        - (vertices[2].x - vertices[0].x) * (verticesNDC[1].z - verticesNDC[0].z)) / det;
    const float maxDepthSlope = std::max(fabsf(dzdx), fabsf(dzdy));

    const float r = 1.0f / 16777216.0f; // 2^24
    float depthBias = m_slopeScaledDepthBias * maxDepthSlope + m_depthBias * r;
    if (m_depthBiasClamp > 0.0f)
        depthBias = std::clamp(depthBias, -m_depthBiasClamp, m_depthBiasClamp);

    for (size_t y = (size_t)bounding.z; y < (size_t)bounding.w; y++)
    {
        for (size_t x = (size_t)bounding.x; x < (size_t)bounding.y; x++)
        {
            Vector4 cof = RasterSampleTriangle(x, y, vertices[0], vertices[1], vertices[2]);
            if (cof.x >= 0.0f)
            {
                // 重心插值
                // RasterSampleTriangle方法中。第二个点 和 第三个点传入被对调
                Vector4 normal = m_vertices[indices[0]].normal * cof.x + m_vertices[indices[1]].normal * cof.z + m_vertices[indices[2]].normal * cof.y;
                //if (normal.z > 0.0000001)   // 背面剔除，临时方案
                //{
                //    continue;
                //}

                Vector4 positionNDC = verticesNDC[0] * cof.x + verticesNDC[1] * cof.z + verticesNDC[2] * cof.y;

                float depth = positionNDC.z;
                if (tempIndex == 1)
                {
                    depth += depthBias;
                }

                if (depth < GetDepthValue(x, y))
                {
                    Vector4 texcoord = m_vertices[indices[0]].texcoord * cof.x + m_vertices[indices[1]].texcoord * cof.z + m_vertices[indices[2]].texcoord * cof.y;

                    PixelShader(x, y, normal, texcoord);
                    SetDepthValue(x, y, depth);
                }
            }
        }
    }

    return Vector4();
}

Vector4 SoftwareRasterizationTest::RasterSampleTriangle(int inX, int inY, const const Vector4& inA, const Vector4& inC, const Vector4& inB)
{
    float beta_0 = (inA.y - inC.y) * inX + (inC.x - inA.x) * inY + inA.x * inC.y - inC.x * inA.y;
    float beta_1 = (inA.y - inC.y) * inB.x + (inC.x - inA.x) * inB.y + inA.x * inC.y - inC.x * inA.y;
    float beta = beta_0 / beta_1;
    if (beta < 0.0f || beta>1.0f) {
        return Vector4(-1.0f, -1.0f, -1.0f, -1.0f);//alpha,beta,gamma
    }
    float gamma_0 = (inA.y - inB.y) * inX + (inB.x - inA.x) * inY + inA.x * inB.y - inB.x * inA.y;
    float gamma_1 = (inA.y - inB.y) * inC.x + (inB.x - inA.x) * inC.y + inA.x * inB.y - inB.x * inA.y;
    float gamma = gamma_0 / gamma_1;
    if (gamma < 0.0f || gamma>1.0f) {
        return Vector4(-1.0f, -1.0f, -1.0f, -1.0f);//alpha,beta,gamma
    }
    float alpha = 1.0f - beta - gamma;
    return Vector4(alpha, beta, gamma, 1.0);
}

NAMESPACE_XYH_END

