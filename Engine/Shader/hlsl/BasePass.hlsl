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
}

void MainVS(
    in float3 inPosition : POSITION,
    in float4 inTangentX : TANGENTX,
    in float4 inTangentZ : TANGENTZ,
    in uint inInstanceID : SV_InstanceID, 
    out float4 outPositionCS : SV_Position)
{
    float4 positionMS = float4(inPosition, 1.0f);
    float4 positionWS = mul(positionMS, m_modelMatrices[inInstanceID]);
    positionWS = float4(positionWS.xyz - m_cameraPositionWS.xyz, 1.0f);
    float4 positionVS = mul(positionWS, m_viewMatrixWithoutTranslate);
    outPositionCS = mul(positionVS, m_projMatrix);
}

void MainPS(
    out float4 outRT0 : SV_Target0,
    out float4 outRT1 : SV_Target1,
    out float4 outRT2 : SV_Target2,
    out float4 outRT3 : SV_Target3)
{
    outRT0 = float4(0.0f, 0.0f, 0.0f, 0.0f);
    outRT1 = float4(0.0f, 0.0f, 0.0f, 0.0f);
    outRT2 = float4(0.0f, 0.0f, 0.0f, 0.0f);
    outRT3 = float4(0.0f, 0.0f, 0.0f, 0.0f);
}