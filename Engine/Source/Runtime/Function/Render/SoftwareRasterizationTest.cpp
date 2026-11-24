#include "SoftwareRasterizationTest.h"
#include <windows.h>
#include "WindowSystem.h"

NAMESPACE_XYH_BEGIN
static int gCanvasWidth = 0, gCanvasHeight = 0;
static HDC gWindowCompatibleDC = nullptr;
static HDC gWindowCanvasDC = nullptr;
static unsigned int* gBackgroundColorBuffer = nullptr;
static unsigned short* gBackgroundDepthBuffer = nullptr;
static HBITMAP gColorBitmap = nullptr;

static std::vector<Vector4> gTestVerticesData = {
    Vector4(-0.5f, -0.5f, 0.0f, 1.0f),
    Vector4(0.0f, 0.5f, 0.0f, 1.0f),
    Vector4(0.5f, -0.5f, 0.0f, 1.0f)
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
    gBackgroundDepthBuffer = new unsigned short[windowSize[0] * windowSize[1]]; // 深度

    m_modelMatrix.makeTrans(0.0f, 0.0f, 2.0f);
    m_modelMatrix = m_modelMatrix.transpose();  // 变为行矩阵

    m_projectionMatrix = Math::makePerspectiveMatrixRS(Radian(Degree(60.0f)), float(windowSize[0]) / float(windowSize[1]), 0.1f, 1000.0f);
    m_projectionMatrix = m_projectionMatrix.transpose();

    SetVertexCount(3);
}


SoftwareRasterizationTest::~SoftwareRasterizationTest()
{
}

void SoftwareRasterizationTest::RenderOneFrame()
{
    // clear
    for (size_t y = 0; y < gCanvasHeight; y++)
    {
        for (size_t x = 0; x < gCanvasWidth; x++)
        {
            SetPixelColor(x, y, 41, 77, 121, 255);
        }
    }

    DrawCall();

    BitBlt(gWindowCanvasDC, 0, 0, gCanvasWidth, gCanvasHeight, gWindowCompatibleDC, 0, 0, SRCCOPY);
    Sleep(1);
}

Vector4 SoftwareRasterizationTest::VertexShader(const Vector4& inPosition, const Matrix4x4& inModelMatrix, const Matrix4x4& inViewMatrix, const Matrix4x4& inProjectionMatrix)
{
    Vector4 positionWS = inPosition * inModelMatrix;
    return positionWS * inViewMatrix * inProjectionMatrix;
}

void SoftwareRasterizationTest::PixelShader(int inX, int inY)
{
    SetPixelColor(inX, inY, 255, 255, 255, 255);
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
}

void SoftwareRasterizationTest::DrawCall()
{
    std::vector<Vector4> verticesWS;    // world space
    verticesWS.resize(m_vertexCount);
    for (size_t i = 0; i < m_vertices.size(); i++)
    {
        verticesWS[i] = VertexShader(m_vertices[i], m_modelMatrix, m_viewMatrix, m_projectionMatrix);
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
        verticesSS[i] += Vector4(0.5f, 0.5f, 0.0f, 0.0f);
        verticesSS[i].y = 1.0f - verticesSS[i].y;
        verticesSS[i].x *= (float(gCanvasWidth) - 1.0f);
        verticesSS[i].y *= (float(gCanvasHeight) - 1.0f);
    }

    RasterSample(verticesSS);
}

Vector4 SoftwareRasterizationTest::RasterSample(const std::vector<Vector4>& vertices)
{
    for (size_t i = 0; i < vertices.size() / 3; i++)
    {
        for (size_t y = 0; y < gCanvasHeight; y++)
        {
            for (size_t x = 0; x < gCanvasWidth; x++)
            {
                Vector4 cof = RasterSampleTriangle(x, y, vertices[i * 3], vertices[i * 3 + 1], vertices[i * 3 + 2]);
                if (cof.x >= 0.0f)
                {
                    PixelShader(x, y);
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

