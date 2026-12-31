cbuffer GlobalConstants : register(b0)
{
    float4x4 m_projViewMatrix;
    float4x4 m_projMatrix;
    float4x4 m_viewMatrix;
    float4x4 m_viewMatrixWithoutTranslate; // 此ViewMatrix不允许带相机偏移 123
    uint4 m_misc0;
    float4 m_cameraPositionWS;
    float4 m_viewDirectionWS;
    float4x4 m_modelMatrices[2];
    float4x4 m_ITModelMatrix[2];
}

void MainVS(
    in float2 inPositionNDC : POSITION,
    in float2 inTexcoord : TEXCOORD,
    out float4 outPositionCS : SV_Position)
{
    outPositionCS = float4(inPositionNDC, 0.0f, 1.0f);
}

void MainPS(
    in float4 inPosition : SV_Position,
    out float4 outRT0 : SV_Target0)
{
    outRT0 = float4(0.0f, 0.0f, 0.0f, 0.0f); // SceneColor
}