cbuffer GlobalConstants : register(b0)
{
    float4x4 m_projViewMatrix;
    float4x4 m_projMatrix;
    float4x4 m_viewMatrix;
    float4x4 m_viewMatrixWithoutTranslate; // 此ViewMatrix不允许带相机偏移 123
    uint4 m_misc0;
    float4 m_cameraPositionWS;
    float4 m_viewDirectionWS;
}

float4 MainVS(in float3 inPosition : POSITION) : SV_Position
{
    float4 positionWS = float4(inPosition, 1.0f);
    positionWS = float4(positionWS.xyz - m_cameraPositionWS.xyz, 1.0f);
    float4 positionVS = mul(positionWS, m_viewMatrixWithoutTranslate);
    float4 positionCS = mul(positionVS, m_projMatrix);
    return positionCS;

}