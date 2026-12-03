#include "World.h"
#include "WoW/Common/MapDefs.h"
#include <cfloat>
#include <cstdlib>
#include <new>
#include <algorithm>
#include <cmath>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Streaming/Streaming.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/RCString.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Gxu/GxuScene.h"
#include "Engine/Source/Model2/M2Cache.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShaderEffectManager.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CBoundingBox.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Tempest/CRect.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "WoW/Common/AaBsp.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/LoadingScreen.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/ClipInfo.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/LiquidEnvironment.h"
#include "WoW/Source/WorldClient/LiquidGeomFactories.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/Particulate.h"
#include "WoW/Source/WorldClient/ShadowQuery.h"
#include "WoW/Source/WorldClient/SortTable.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "WoW/Source/WorldClient/WorldView.h"
#include "WoW/Source/WorldClient/Zones.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include <malloc.h>
#include <cstdio>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "CMap.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#ifdef WOWDECOMP_DEBUG_FEATURES
#include "WoW/Source/DebugFeatures.h"
#endif
#include <cstring>
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#if defined(_MSC_VER)
#else
#include <alloca.h>
#endif
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C34Matrix.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/MapChunkLiquid.h"
#include "WoW/Source/WorldClient/WaterRipple.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"

static const int32_t MAX_SOUND_EXT_LEVEL = 9999;
static const int32_t MIN_SOUND_EXT_LEVEL = 2;

// STATIC: 0x00ADEE48
static const char* s_zonePaths[11] = {
    "L 415.58442,531.25541 L 387.74026,529.59307 L 385.80086,526.82251 L 385.7316,520.17316 L 375.1342,520.8658 L 374.64936,522.04329 L 373.4026,522.11255 L 372.36364,520.8658 L 365.57576,520.72727 L 365.43723,519.06493 L 348.67533,518.78788 L 343.27273,515.87879 L 334.96104,515.87879 L 333.2987,517.26406 L 319.03031,517.54113 L 243.94805,475.29004 L 225.9394,566.44155 L 266.25109,632.93506 L 350.19914,653.71429 L 415.47711,629.01747 L 416.3857,586.28568 L 417.80507,564.21323 L 415.74891,558.96969 L 420,549.41992 L 420.329,545.35065 L 417.70834,543.36003 L 417.79667,534.77107 z",
    "L 542.47619,512.69264 L 526.68398,512.27706 L 520.24243,507.15151 L 511.30736,502.02597 L 499.87879,501.47186 L 497.45455,505.48918 L 490.8052,505.48918 L 485.67966,503.34199 L 481.24675,496.7619 L 478.68398,497.03896 L 476.46753,500.50216 L 469.33334,503.54978 L 468.64069,506.38961 L 464.62338,509.85282 L 464.13853,512.76191 L 459.98268,512.7619 L 459.77489,519.48052 L 461.71429,521.28138 L 461.71429,529.59307 L 459.91342,531.53247 L 452.57143,532.50216 L 452.29437,530.83983 L 448.9697,529.87013 L 444.67533,529.87013 L 440.1039,534.58009 L 435.94805,534.71861 L 435.4632,536.45022 L 426.73593,536.24242 L 420.98701,535.68831 L 417.66234,534.99567 L 417.69697,543.34199 L 420.41559,545.36796 L 420.08658,549.54112 L 417.33334,555.30736 L 415.82685,558.9264 L 417.78355,564.20779 L 416.33156,585.52293 L 415.58849,629.51631 L 543.25237,643.44281 L 561.20821,606.2407 L 561.7316,571.5671 L 562.26195,560.9602 L 563.47509,556.54987 L 561.86725,540.03549 L 558.82251,536.24242 L 558.82251,531.94805 L 561.59307,527.37662 L 560.91028,525.07903 L 565.40464,521.28834 L 569.08547,517.3897 L 563.12877,516.65156 L 562.10848,514.5974 L 557.77147,517.15398 L 554.80062,518.02325 L 553.81376,515.66677 L 557.04829,511.88812 L 555.35931,506.73593 L 546.63204,506.5974 z",
    "L 658.42424,491.91342 L 652.74459,491.77489 L 651.08225,493.99134 L 650.8052,500.64069 L 646.64935,503.41125 L 641.94924,503.53298 L 638.79671,507.07733 L 628.46448,507.95892 L 626.12391,509.59987 L 625.75179,512.5385 L 610.24718,522.06959 L 609.40905,523.93072 L 601.56576,524.4008 L 595.21146,524.65409 L 589.00962,523.67743 L 588.19575,521.44129 L 585.09363,520.47975 L 584.84817,517.78375 L 568.95883,517.49358 L 565.64112,521.19039 L 560.6738,525.07903 L 561.59307,527.37662 L 558.68398,531.94805 L 558.82251,536.38095 L 561.67134,540.13345 L 563.57305,556.70521 L 562.3599,560.84544 L 561.21229,606.81111 L 561.22741,606.68005 L 590.12987,579.74026 L 602.18182,576.41559 L 602.87446,570.73593 L 603.98269,567.82684 L 607.37662,567.61905 L 608.62338,561.66233 L 611.84417,559.51515 L 615.16883,554.87446 L 617.13524,550.32961 L 621.18672,547.21005 L 624.99578,548.5234 L 632.57923,547.92932 L 638.39647,548.02789 L 642.10114,549.581 L 644.97464,552.13844 L 649.26806,552.72185 L 654.3234,551.1927 L 657.78565,548.10512 L 663.76937,546.6079 L 667.29423,544.86825 L 675.30159,547.4159 L 683.83518,550.88307 L 695.15021,565.17313 L 724.6491,565.13046 L 695.84514,480.29575 z",
    "L 695.15101,565.24834 L 700.56477,576.68657 L 697.71973,584.91303 L 686.93483,589.08304 L 681.55461,592.64502 L 673.43847,598.56199 L 668.30068,598.00275 L 663.33606,595.08855 L 657.87412,586.26043 L 653.58968,584.60114 L 649.44376,585.40072 L 644.95152,588.55529 L 638.03018,592.4809 L 630.5201,592.597 L 621.9018,590.42739 L 616.20779,587.60173 L 609.14285,581.12554 L 607.30736,575.2381 L 607.16883,567.82684 L 603.84416,567.68831 L 602.87446,570.87446 L 602.04329,576.69263 L 589.85282,579.74026 L 561.01997,606.89803 L 543.41895,643.54753 L 552.78099,681.70681 L 573.81856,706.89785 L 647.85055,713.01615 L 727.44446,698.80992 L 740.88647,644.79209 L 724.61693,565.08148 z",
    "L 617.05115,550.47504 L 615.15582,554.83316 L 611.74927,559.54239 L 608.63947,561.63364 L 607.37795,567.55746 L 607.25131,575.52354 L 609.15926,581.22073 L 616.15564,587.61752 L 621.81081,590.47067 L 630.45837,592.58916 L 638.02497,592.45064 L 645.11439,588.55576 L 649.45702,585.33672 L 653.57925,584.59931 L 657.94984,586.35119 L 663.32795,595.21626 C 663.32795,595.21626 668.35699,598.07783 668.35699,598.07783 L 673.47556,598.49761 L 681.76985,592.51426 L 686.96945,589.08118 L 697.80117,584.88116 L 700.53681,576.62337 L 695.18955,565.25915 L 683.76721,550.72629 L 675.03046,547.40227 L 667.24876,544.8374 L 663.74426,546.58508 L 657.76307,548.15367 L 654.24669,551.24259 L 649.19952,552.74119 L 644.95435,552.06065 L 642.01606,549.582 L 638.37549,548.08022 L 632.72308,547.91719 L 624.92493,548.38524 L 621.13077,547.06675 z",
    "L 497.59308,353.80086 L 481.66234,354.07792 L 385.80416,370.15744 L 326.81176,411.95793 L 354.00415,452.83963 L 356.12433,449.18867 L 358.49253,449.47677 L 360.63529,453.37524 L 377.47237,453.15916 L 384.34428,453.53416 L 389.45302,456.39572 L 403.53247,466.83983 L 406.23377,471.75757 L 412.46753,478.19913 L 412.88311,491.5671 L 421.61039,491.70563 L 421.74892,489.76624 L 431.58441,489.62771 L 434.56277,493.36797 L 440.45022,494.12988 L 446.61472,496.48485 L 449.59308,500.77922 L 451.04762,505.76624 L 453.67539,506.92368 L 456.54806,510.72589 L 460.00845,510.65891 L 460.04044,512.74692 L 463.94162,512.72891 L 464.62532,509.93217 L 468.70145,506.31075 L 469.30022,503.61989 L 476.46191,500.43926 L 478.72589,497.06273 L 481.43067,496.77175 L 481.34376,494.96248 L 475.42857,492.46753 L 473.42051,490.20907 L 471.09957,486.71862 L 470.96104,480.62338 L 473.35065,477.64502 L 474.94373,473.76623 L 479.61311,472.9242 L 486.61117,468.15311 L 489.64057,467.93101 L 489.86113,470.65471 L 496.48862,470.67711 L 499.79142,474.54366 L 503.33665,474.46216 L 505.60049,478.70967 L 509.80373,479.18228 L 519.5481,479.3432 L 519.52623,475.00197 L 516.97623,471.45727 L 516.5734,468.91689 L 513.78097,465.71852 L 506.69417,460.54611 L 506.54009,453.78116 L 501.10287,444.25446 L 500.52499,433.89126 L 497.44783,433.29732 L 497.59308,408.31168 z",
    "L 412.45434,478.09436 L 406.54061,471.96297 L 403.37534,466.73863 L 394.16765,459.68593 L 389.46584,456.25753 L 384.17632,453.51482 L 376.92771,453.22096 L 360.56936,453.41686 L 358.80618,449.40074 L 356.16142,449.20483 L 353.92036,452.92709 L 326.87313,411.98224 L 243.65219,475.1056 L 318.68554,517.07028 L 333.534,517.4789 L 335.00332,515.91164 L 343.23147,516.00959 L 348.7169,518.85026 L 365.36912,518.94822 L 365.66298,520.71139 L 372.32386,520.9073 L 373.51612,522.21432 L 374.70346,522.07579 L 375.26249,520.80934 L 385.71982,520.2167 L 389.80971,517.39343 L 394.31518,512.97709 L 397.13207,509.10034 L 402.94499,502.34473 L 409.20709,497.34584 L 412.92815,491.4214 z",
    "L 497.52381,385.87012 L 497.31602,433.38528 L 500.50217,433.87013 L 501.19481,444.05194 L 506.59741,453.74892 L 506.73594,460.53679 L 513.73927,465.6626 L 516.54638,468.89212 L 516.96245,471.54364 L 519.49106,474.95708 L 519.52617,479.54801 L 519.29757,485.57887 L 522.68513,487.44333 L 540.71684,487.39769 L 543.89051,486.15093 L 546.10288,484.75605 L 549.63908,484.82328 L 549.81818,479.86147 L 559.65368,479.44589 L 559.65368,475.98268 L 563.04762,475.08225 L 570.25108,474.52813 L 570.94373,468.64069 L 577.38528,468.64069 L 576.69264,463.65368 L 581.95671,460.74459 L 584.72727,462.68398 L 592.90043,462.54545 L 593.87013,458.66667 L 634.45888,458.66667 L 634.8052,443.84415 L 641.59308,443.63636 L 642.00866,386.07792 L 593.67422,354.19269 L 497.42571,353.74348 z",
    "L 434.6833,493.4155 L 431.5591,489.5666 L 421.74892,489.6277 L 421.61039,491.5671 L 412.81385,491.42857 L 409.0736,497.24675 L 402.90909,502.37229 L 397.02164,509.2987 L 394.11255,513.17749 L 389.74892,517.4026 L 385.76039,520.14744 L 385.84527,526.88454 L 387.80724,529.60553 L 401.6142,530.50597 L 415.65119,531.25887 L 417.99501,534.96372 L 420.71323,535.60043 L 426.6942,536.20207 L 435.4797,536.57301 L 435.99408,534.62088 L 440.10816,534.42498 L 444.71201,529.82113 L 448.92404,529.82113 L 452.25448,530.89863 L 452.6463,532.26998 L 459.699,531.48635 L 461.75603,529.42931 L 461.65808,521.39707 L 459.699,519.34003 L 459.97606,512.71769 L 460.02529,510.62296 L 456.67887,510.60734 L 453.57677,506.7564 L 451.0751,505.99281 L 449.65176,501.16809 L 446.77137,496.50482 L 440.60266,494.0864 z",
    "L 642.15663,386.15103 L 641.52833,443.72348 L 634.72906,443.72601 L 634.52127,458.70639 L 593.70032,458.70639 L 593.01464,462.72251 L 584.59058,462.72251 L 582.06058,460.90196 L 576.75425,463.70205 L 577.4182,468.73745 L 570.85816,468.70876 L 570.34208,474.64423 L 562.87752,475.15777 L 559.71022,475.84837 L 559.61227,479.57063 L 549.71889,479.86449 L 549.64963,484.92246 L 550.60048,486.42743 L 550.60048,492.01081 L 549.71889,492.79445 L 549.71889,495.83103 L 546.68231,499.16147 L 546.58436,506.70394 L 555.49819,506.70394 L 556.86955,511.89551 L 553.82109,515.68704 L 554.75778,517.92127 L 557.82502,517.04701 L 562.09501,514.5126 L 563.04066,516.49936 L 569.01587,517.33443 L 584.91316,517.84232 L 585.012,520.48302 L 588.11694,521.49503 L 589.09648,523.94388 L 595.16964,524.53161 L 600.85099,524.43364 L 609.373,523.94388 L 610.05867,521.9848 L 618.18887,516.89118 L 625.63338,512.38529 L 626.22112,509.54461 L 628.66996,508.07531 L 638.56334,507.19371 L 641.99174,503.56941 L 646.59558,503.47145 L 650.80761,500.53283 L 651.10148,493.87194 L 652.66874,491.81491 L 658.53021,491.88417 L 695.82532,480.31081 L 677.03249,424.56931 z",
    "L 519.29515,485.58511 L 519.52617,479.54801 L 509.69114,479.18656 L 505.57186,478.7797 L 503.42658,474.56332 L 499.65934,474.56359 L 496.37696,470.65044 L 489.78598,470.68855 L 489.70965,467.82033 L 486.61957,468.09573 L 479.68237,472.87522 L 474.97836,473.80086 L 473.07359,477.78355 L 470.92641,480.65801 L 471.1342,486.64935 L 473.37993,490.21746 L 473.4716,490.31815 L 475.42857,492.46753 L 477.67966,493.4026 L 481.41992,494.96104 L 481.52381,496.83116 L 485.81818,503.54978 L 490.8052,505.35065 L 497.31602,505.35065 L 499.80953,501.47186 L 511.30736,502.02597 L 520.17316,507.01299 L 520.17316,507.01299 L 526.68398,512.13853 L 542.19914,512.55411 L 546.63204,506.5974 L 546.77056,499.25541 L 549.67965,495.65368 L 549.67965,492.88312 L 550.64935,491.63636 L 550.51082,486.37229 L 549.59011,484.92123 L 545.80206,484.85713 L 543.63817,486.25371 L 540.65057,487.4923 L 522.69277,487.41222 z",
};

// STATIC: 0x00ADEED8
static float s_preloadX = FLT_MAX;

// STATIC: 0x00ADEEDC
static float s_preloadY = FLT_MAX;

// STATIC: 0x00CD775C
static uint32_t s_preloadCount;

// STATIC: 0x00ADEEE4
float CWorld::s_unk_ADEEE4 = 0.94f;

// STATIC: 0x00ADEEB8
float CWorld::detailDoodadDist = 70.0f;

// STATIC: 0x00ADEEC4
int32_t World::lodMax = 3;

// STATIC: 0x00ADEEC8
int32_t World::lodMin = 2;

// STATIC: 0x00ADEF58
static Zone s_zones[11] = {
    { 571, -1, 914, ZonePath(s_zonePaths[0]) },
    { 571, -1, 825, ZonePath(s_zonePaths[1]) },
    { 571, -1, 959, ZonePath(s_zonePaths[2]) },
    { 571, -1, 862, ZonePath(s_zonePaths[3]) },
    { 571, -1, 1847, ZonePath(s_zonePaths[4]) },
    { 571, -1, 1703, ZonePath(s_zonePaths[5]) },
    { 571, -1, 1796, ZonePath(s_zonePaths[6]) },
    { 571, -1, 1777, ZonePath(s_zonePaths[7]) },
    { 571, -1, 1792, ZonePath(s_zonePaths[8]) },
    { 571, -1, 1589, ZonePath(s_zonePaths[9]) },
    { 571, -1, 1740, ZonePath(s_zonePaths[10]) },
};

// STATIC: 0x00ADF168
C44Matrix World::idMat;

// STATIC: 0x00ADF1A8
TSExplicitList<SWModelFadeout, offsetof(SWModelFadeout, m_link)> s_fadeoutList;

// STATIC: 0x00ADF1B4
TSExplicitList<SWModelFadeout, offsetof(SWModelFadeout, m_link)> s_fadeoutDataPool;

// STATIC: 0x00CB753C
int32_t CWorld::bShowSimpleDoodads;

// STATIC: 0x00CD7540
int32_t CWorld::bLoadSimpleDoodads;

// STATIC: 0x00CD7544
Weather* World::s_weather;

// STATIC: 0x00CD7548
Particulate* CWorld::particulate;

// STATIC: 0x00CD754C
CM2Scene* World::s_m2Scene;

// STATIC: 0x00CD7550
int32_t CWorld::shadowMipLevel;

// STATIC: 0x00CD7554
HTEXTURE CWorld::shadowModTexture;

// STATIC: 0x00CD7658
int32_t CWorld::s_worldPoolUsage;

// STATIC: 0x00CD765C
int32_t CWorld::terrainAlphaBitDepth;

// STATIC: 0x00CD7660
uint32_t CWorld::maxLights;

// STATIC: 0x00CD7664
int32_t CWorld::enableLayerCnt;

// STATIC: 0x00CD7668
float CWorld::farFog;

// STATIC: 0x00CD766C
int32_t CWorld::detailDoodadAlphaRef;

// STATIC: 0x00CD7670
int32_t CWorld::detailDoodadTest;

// STATIC: 0x00CD7674
float World::groundEffectDistValueSqr;

// STATIC: 0x00CD7678
WorldStatus CWorld::status;

// STATIC: 0x00CD768C
int32_t CWorld::chunkCnt;

// STATIC: 0x00CD7690
int32_t CWorld::frameCnt;

// STATIC: 0x00CD7694
int32_t CWorld::s_elapsedTicks;

// STATIC: 0x00CD769C
float CWorld::s_elapsedTimeSec;

// STATIC: 0x00CD774C
uint32_t CWorld::enables;

// STATIC: 0x00CD7750
uint32_t CWorld::enables2;

#if defined(WOWDECOMP_DEBUG_FEATURES) || defined(WOWDECOMP_TOOL_FEATURES)
// Port: see World.h.
uint32_t CWorld::debugEnables;

bool CWorld::NoPortalCulling() {
    return (CWorld::debugEnables & DebugEnables::DebugEnable_NoPortalCulling) != 0;
}

void CWorld::SetNoPortalCulling(bool on) {
    if (on) {
        CWorld::debugEnables |= DebugEnables::DebugEnable_NoPortalCulling;
    } else {
        CWorld::debugEnables &= ~DebugEnables::DebugEnable_NoPortalCulling;
    }
}

// Both bounds are the WMO's own (MOGI), in its space.
bool CWorld::NoPortalCullingHidesGroup(const CMapObj* mapObj, uint32_t groupNum) {
    if (!CWorld::NoPortalCulling() || !mapObj->isGroupLoaded) {
        return false;
    }

    const SMOGroupInfo& group = mapObj->groupInfo[groupNum];

    if ((group.flags & (CMapObjGroup::MOGP_FLAGS::F_EXTERIOR | CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW)) != CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) {
        return false;
    }

    for (int32_t i = 0; i < mapObj->groupInfoCount; i++) {
        const SMOGroupInfo& other = mapObj->groupInfo[i];

        if (!(other.flags & (CMapObjGroup::MOGP_FLAGS::F_EXTERIOR | CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW)) && other.boundingBox.Intersects(group.boundingBox)) {
            return true;
        }
    }

    return false;
}
#endif

// STATIC: 0x00CD7754
uint32_t CWorld::m_M2PassMask;

// STATIC: 0x00CD8624
uint32_t CWorldScene::s_unused_CD8624;

// STATIC: 0x00CD8774
uint32_t CWorldScene::s_unused_CD8774;

// STATIC: 0x00CD7758
float CWorld::s_unk_CD7758;

// STATIC: 0x00CD76B0
static float profTimes[30];

// STATIC: 0x00CD7728
static int32_t profIdx;

// STATIC: 0x00CD7740
int32_t s_disableAreaAmbient;

// STATIC: 0x00CD7764
static void (*s_FrameCntCallback)();

// STATIC: 0x00ADEE78
static C2Vector s_texVectSpeed[8] = { C2Vector(-1.0f, 0.0f), C2Vector(-1.0f, 1.0f), C2Vector(0.0f, 1.0f), C2Vector(1.0f, 1.0f), C2Vector(1.0f, 0.0f), C2Vector(1.0f, -1.0f), C2Vector(0.0f, -1.0f), C2Vector(-1.0f, -1.0f) };

// STATIC: 0x00CD7784
CAaBox CWorld::s_groupAreaOfInterest;

// STATIC: 0x00CD779C
CAaBox CWorld::s_objectAreaOfInterest;

// STATIC: 0x00CD77B8
static TSGrowableArray<CM2Model*> s_unk_CD77B8;

// STATIC: 0x00CD77C8
CiRect CWorld::chunkRect;

// STATIC: 0x00CD77D8
CiRect CWorld::gbChunkRect;

// STATIC: 0x00CD77E8
CiRect CWorld::gbChunkRectOld;

// STATIC: 0x00CD77F8
C4Vector World::texVect[8];

// STATIC: 0x00CD7878
uint32_t CWorld::shadowColor;

// STATIC: 0x00ADEECC
float World::s_horizonFarClipScale = 1.0f;

// STATIC: 0x00ADEED0
float World::s_horizonNearClipScale = 0.7f;

// STATIC: 0x00ADEED4
float World::s_nearClip = 0.1f;

// STATIC: 0x00CD7734
static CM2Model* s_unk_CD7734;

// STATIC: 0x00CD7738
static CM2Model* s_unk_CD7738;

// STATIC: 0x00CD773C
int32_t World::s_detailDoodadDensity;

// STATIC: 0x00CD7744
float World::s_prevFarClip;

// STATIC: 0x00CD7748
float World::farClip;

// STATIC: 0x00ADEEE0
int32_t World::s_texCacheDirty = 1;

// STATIC: 0x00CD7760
uint32_t World::s_texCacheOverride;

// STATIC: 0x00CDFFD0
int32_t World::s_waterLOD;

// STATIC: 0x00CD8790
float s_viewerLiquidDepth;


// STATIC: 0x00CD8798
int32_t CWorldScene::frustumIndex;

// STATIC: 0x00CDB108
C3Vector CWorldScene::s_frustumCorners[8];

// STATIC: 0x00CDB168
CWFrustum CWorldScene::frustumStack[32];

// STATIC: 0x00CD8F90
C4Plane CWorldScene::camPlaneXY;

// STATIC: 0x00CD9048
CSortTable CWorldScene::sortTable;

// STATIC: 0x00CDFFF4
CALLBACK_FUNC World::s_loadProgressCallback;

// STATIC: 0x00CDFFF0
void* World::s_loadProgressParam;

// STATIC: 0x00CDD0E8
TSGrowableArray<CPortalView> CWorldScene::s_exteriorPortalViews;

// STATIC: 0x00CDD0F8
TSGrowableArray<CPortalView> CWorldScene::s_portalViews;

// STATIC: 0x00CD7558
static CImVector s_shadowModPixels[64];

// STATIC: 0x00CD7778
C3Vector World::s_currentWorldPos;

// STATIC: 0x00ADF460
C44Matrix CWorldScene::s_clipBufferMatrix;

// STATIC: 0x00ADF4A0
CBarrier CWorldScene::s_barrier;

// STATIC: 0x00ADF628
C44Matrix CWorldScene::projMatrix;

// STATIC: 0x00CD872C
uint32_t CWorldScene::nDoodadsRendered;

// STATIC: 0x00CD8938
float CWorldScene::s_clipBuffer[384];

// STATIC: 0x00CD8F74
C3Vector CWorldScene::camVec;

// STATIC: 0x00CD8F80
C4Plane CWorldScene::camPlane;

// STATIC: 0x00ADF570
CPortalView CWorldScene::s_worldPortalView;

// STATIC: 0x00ADF58C
CPortalView CWorldScene::frustumPortalView;

// STATIC: 0x00ADF5A8
C44Matrix CWorldScene::s_viewProjMatrix;

// STATIC: 0x00ADF5E8
C44Matrix CWorldScene::viewMatrix;

// STATIC: 0x00CD861C
char* CWorldScene::s_interiorSkybox;

// STATIC: 0x00CD8620
int32_t CWorldScene::s_interiorGroupRendered;

// STATIC: 0x00CD87A4
CMapObjDef* CWorldScene::s_viewerMapObjDef;

// STATIC: 0x00CD87AC
float CWorldScene::s_lodFarClip;

// STATIC: 0x00CD8F44
CAaBox CWorldScene::boundingBox;

// STATIC: 0x00CD8FB0
CBoundingBox CWorldScene::viewPort;

// STATIC: 0x00CD8FC8
C4Vector CWorldScene::s_viewProjW;

// STATIC: 0x00CDB0D4
TSGrowableArray<uint32_t> CWorldScene::s_viewerMapObjGroups;

// STATIC: 0x00CDB0F4
CiRect CWorldScene::s_frustumChunkRect;

// STATIC: 0x00CDD108
CFrustum CWorldScene::s_clipFrustum;

// STATIC: 0x00CD8778
BOOL CWorldScene::s_hasPendingExteriorGroups;

// STATIC: 0x00CD7770
WOWGUID s_highlightedObjectGuid;

// STATIC: 0x00CD8770
uint32_t CWorldScene::s_chunksRendered;

// STATIC: 0x00CD8780
float CWorldScene::s_occlusionNearDepth;

// STATIC: 0x00CD8784
float CWorldScene::s_occlusionFarDepth;

// STATIC: 0x00CD87B8
uint8_t CWorldScene::s_clipBufferMask[384];

// STATIC: 0x00CD87A0
CMapObjDef* CWorldScene::s_viewerMovedMapObjDef;

// STATIC: 0x00CDB0E4
TSGrowableArray<uint32_t> CWorldScene::s_viewerMovedMapObjGroups;

// STATIC: 0x00ADF6B4
TSList<void, TSGetExplicitLink<void> > CWorldScene::s_unkList9FreeList = TSExplicitList<void, 8>();

// STATIC: 0x00ADF530
C44Matrix CWorldScene::camTransportView;

// STATIC: 0x00CE04B0
int32_t (*World::s_objectCollisionCallback)(WOWGUID* guid, uintptr_t param, World::ObjectCollisionData* data, uint32_t flags);

// STATIC: 0x00ADEE74
static const char* s_invisibleStalkerModel = "InvisibleStalker.m2";

// STATIC: 0x00ADF4F0
C44Matrix CWorldScene::camTransportMtx;

// STATIC: 0x00CD8788
WOWGUID CWorldScene::camTransportGUID;

// VERIFY: 8564474b manual
// OFFSET: 0x005EEB70
void World::SetTexLodBias(float bias) {
}

// VERIFY: 64ab1743 auto
// OFFSET: 0x0077EC80
bool World::MapIsDungeon() {
    return CMap::bDungeon != 0;
}

// VERIFY: 3a6ff55e auto
// OFFSET: 0x0077EC90
void World::SetLoadProgressCallback(CALLBACK_FUNC callback, void* param) {
    World::s_loadProgressCallback = callback;
    World::s_loadProgressParam = param;
}

// VERIFY: e5c4a380 manual
// OFFSET: 0x0077ED40
static void ZonesInitialize() {
    for (uint32_t i = 0; i < sizeof(s_zones) / sizeof(s_zones[0]); i++) {
        ZonePath& zonePath = s_zones[i].m_zonePath;

        if (zonePath.m_path) {
            for (const char* c = zonePath.m_path; *c != 'z'; c++) {
                if (*c == 'M' || *c == 'L') {
                    zonePath.m_pointCount++;
                }
            }

            zonePath.m_points = static_cast<C2Vector*>(SMemAlloc(sizeof(C3Vector) * zonePath.m_pointCount, __FILE__, __LINE__, 0));

            C2Vector* point = zonePath.m_points;

            for (const char* c = zonePath.m_path; *c != 'z'; c++) {
                if (*c == 'M' || *c == 'L') {
                    const char* x = c + 2;

                    while (*c != ',') {
                        c++;
                    }

                    c++;
                    const char* y = c;

                    while (*c != ' ') {
                        c++;
                    }

                    point->x = atof(x);
                    point->y = atof(y);
                    point++;
                }
            }
        }

        C2Vector* point = zonePath.m_points;

        for (int32_t j = 0; j < zonePath.m_pointCount; j++, point++) {
            point->x += zonePath.m_offsetX;
            float y = (point->y + zonePath.m_offsetY) / 1024.0f;
            point->x *= 33.333332f;
            point->y = y * 34133.332f;

            if (point->x < zonePath.m_bounds.minX) {
                zonePath.m_bounds.minX = point->x;
            }

            if (zonePath.m_bounds.minY > point->y) {
                zonePath.m_bounds.minY = point->y;
            }

            if (zonePath.m_bounds.maxX < point->x) {
                zonePath.m_bounds.maxX = point->x;
            }

            if (zonePath.m_bounds.maxY < point->y) {
                zonePath.m_bounds.maxY = point->y;
            }
        }

        zonePath.m_bounds.minX -= 50.0f;
        zonePath.m_bounds.minY -= 50.0f;
        zonePath.m_bounds.maxX += 50.0f;
        zonePath.m_bounds.maxY += 50.0f;
    }
}

// VERIFY: 5f002705 manual
// OFFSET: 0x0077EED0
void DayNight::FindAndAddZoneLight(const C3Vector* position) {
    DNInfo* info = DayNight::GetInfo();

    if (!info) {
        return;
    }

    C2Vector point(-(position->y - HALF_WORLD_SIZE), -(position->x - HALF_WORLD_SIZE));

    for (uint32_t i = 0; i < sizeof(s_zones) / sizeof(s_zones[0]); i++) {
        const Zone& zone = s_zones[i];
        const ZonePath& path = zone.m_zonePath;

        if (zone.m_mapID != s_mapId || path.m_bounds.minX > point.x || point.y < path.m_bounds.minY || path.m_bounds.maxX < point.x || point.y > path.m_bounds.maxY) {
            continue;
        }

        float distance = FLT_MAX;

        if (CWorldMath::PointInPolygon(path.m_pointCount, path.m_points, point, &distance)) {
            distance = -distance;
        }

        distance -= 50.0f;

        if (distance < 0.0f) {
            info->AddZoneLight(zone.m_lightID, -distance);
        }
    }
}

// VERIFY: 4cdcc272 auto
// OFFSET: 0x0077F1E0
int32_t World::QueryObjectLiquid(CMapEntity* entity, int32_t* liquidType, float* height, int32_t* unknown4) {
    if (!entity) {
        return 0;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);

    if (!(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_IN_LIQUID)) {
        return 0;
    }

    *height = entity->liquidHeight;
    *liquidType = entity->liquidType;
    *unknown4 = 0;

    return 1;
}

// VERIFY: 52533b77 auto
// OFFSET: 0x0077F220
int32_t World::QueryObjectLiquidFlags(CMapEntity* entity, int32_t* flag8, int32_t* flag9) {
    if (!entity) {
        return 0;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);

    if (!(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_IN_LIQUID)) {
        return 0;
    }

    *flag8 = (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_RIPPLES) != 0;
    *flag9 = (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_SPLASHES) != 0;

    return 1;
}

// VERIFY: a72ff48f auto
// OFFSET: 0x0077F290
void World::FindOrCreateDestructibleProxy(CDestructibleProxy* proxy) {
    CDestructibleProxy::FindOrCreate(proxy);
}

// VERIFY: 529917d1 auto
// OFFSET: 0x0077F2A0
void World::FreeDestructibleProxy(CDestructibleProxy* proxy) {
    CDestructibleProxy::FreeMatching(proxy);
}

// VERIFY: f47c89de auto
// OFFSET: 0x0077F2B0
void World::SetObjectCollisionCallback(int32_t (*callback)(WOWGUID* guid, uintptr_t param, ObjectCollisionData* data, uint32_t flags)) {
    World::s_objectCollisionCallback = callback;
}

// VERIFY: 305f137e auto
// OFFSET: 0x0077F360
int32_t World::QueryLiquidStatus(C3Vector* pos, int32_t* liquidType, float* height) {
    int32_t unknown4 = 0;
    return CMap::QueryLiquidStatus(pos, liquidType, height, &unknown4, 0);
}

// VERIFY: 46023465 auto
// OFFSET: 0x0077F390
int32_t World::QueryLiquidSounds(CMapEntity* entity, float radius, TSGrowableArray<World::LiquidQueryResult>& results) {
    if (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INSIDE) {
        uint32_t distance = MAX_SOUND_EXT_LEVEL;
        entity->QueryLiquidSounds(results, &distance);

        if (distance < MIN_SOUND_EXT_LEVEL) {
            CMap::QueryLiquidSounds(&entity->position, radius, results);
        }

        return 1;
    }

    CMap::QueryLiquidSounds(&entity->position, radius, results);

    return 1;
}

// VERIFY: baf0a035 auto
// OFFSET: 0x0077F400
void World::CreateWaterRipple(const C3Vector& pos, float facing, float size, float life, float width, float growth, int32_t type, int32_t player) {
    STORM_ASSERT(life >= 0.0f);

    CMap::CreateWaterRipple(pos, facing, size, life, width, growth, type, player);
}

// VERIFY: e146f1dc auto
// OFFSET: 0x0077F490
void World::SetNearClip(float nearClip) {
    World::s_nearClip = 0.2f;
}

// VERIFY: 632775d6 auto
// OFFSET: 0x0077F4A0
void World::SetHorizonFarClipScale(float scale) {
    World::s_horizonFarClipScale = scale;
}

// VERIFY: 28a08d04 auto
// OFFSET: 0x0077F4B0
void World::SetHorizonNearClipScale(float scale) {
    World::s_horizonNearClipScale = scale;
}

// VERIFY: 32ac5266 manual
// OFFSET: 0x0077F4C0
static void UpdateShadowGxTex(EGxTexCommand command, uint32_t width, uint32_t height, uint32_t face, uint32_t level, void* userArg, uint32_t& texelStrideInBytes, const void*& texels) {
    switch (command) {
        case GxTex_Latch:
            texelStrideInBytes = 4 * width;
            texels = userArg;
            break;

        default:
            break;
    }
}

// VERIFY: 7e2d825d manual
// OFFSET: 0x0077F900
void CWorld::UpdateTextureCacheBudget() {
    if (!World::s_texCacheDirty || World::s_texCacheOverride) {
        return;
    }

    World::s_texCacheDirty = 0;

    uint32_t baseMip = g_theGxDevicePtr->DeviceBaseMipLevel();
    int32_t farClip = static_cast<int32_t>(World::farClip);
    int32_t megabytes;

    if (baseMip) {
        megabytes = farClip <= 177 ? 16 : 32;
    } else {
        megabytes = farClip <= 727 ? 64 : 128;
    }

    g_theGxDevicePtr->TexSetCacheSize(megabytes << 20);
}

// VERIFY: 27c4601b manual
// OFFSET: 0x0077FB90
int32_t World::QueryCameraFog(SMOFog* fog, CMapObjDef** mapObjDef, uint8_t* found, TSGrowableArray<uint32_t>** groups, float* distance) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_GHOST)) {
        return 0;
    }

    *distance = FLT_MAX;
    return CMapEntity::QueryCameraFog(fog, mapObjDef, found, groups, distance);
}

// VERIFY: 7db3332e auto
// OFFSET: 0x00780620
int32_t World::SceneCamLiquidStatus(float* depth) {
    if (depth) {
        *depth = s_viewerLiquidDepth;
    }

    return s_liquidTypeId;
}

// VERIFY: ac1fbe8d auto
// OFFSET: 0x0077EFF0
void CWorld::Render(const C3Vector& cameraPos, float time) {
    CWorldScene::Render(cameraPos, time);
    CheckAndSendBotDetected();
}

// VERIFY: 3fc52c12 auto
// OFFSET: 0x0077F090
int32_t World::QueryObjectInside(CMapEntity* entity) {
    if (!entity) {
        return 0;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->QueryInterior();
}

// VERIFY: a990e60d auto
// OFFSET: 0x0077F9A0
void CBarrier::SetViewerPos(const C3Vector& position) {
    CWorldScene::s_barrier.m_viewerPos = position;
}

// VERIFY: b95e4db0 auto
// OFFSET: 0x0077F9D0
void CWorldScene::RenderParticulate() {
    if ((CWorld::enables & Enables::Enable_Particulates) && s_liquidTypeId) {
        CWorld::particulate->Render();
    }
}

// VERIFY: 623133e8 auto
// OFFSET: 0x0077FCD0
int32_t World::ObjectIsDrawable(CMapBaseObj* baseObj) {
    STORM_ASSERT(baseObj);

    if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
        return static_cast<CMapObjDef*>(baseObj)->IsAllDrawable();
    }

    if (!(baseObj->GetType() & CMapBaseObj::Type_DoodadDef)) {
        return 0;
    }

    CM2Model* model = static_cast<CMapStaticEntity*>(baseObj)->model;

    if (!model) {
        return 1;
    }

    return model->IsDrawable(0, 0);
}

// VERIFY: 86d43bac auto
// OFFSET: 0x0077FD10
int32_t World::ObjectIsLoaded(CMapBaseObj* baseObj) {
    STORM_ASSERT(baseObj);

    if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(baseObj);

        if (!mapObjDef->IsAllLoaded()) {
            return 0;
        }

        return mapObjDef->mapObj->IsAllLoaded();
    }

    if (!(baseObj->GetType() & CMapBaseObj::Type_DoodadDef)) {
        return 0;
    }

    CM2Model* model = static_cast<CMapStaticEntity*>(baseObj)->model;

    if (!model) {
        return 1;
    }

    return model->IsLoaded(0, 0);
}

// VERIFY: d8d20c5a auto
// OFFSET: 0x0077F340
bool World::GetTris(const CAaBox& box, World::TriData* triData, uint32_t flags) {
    return CMap::QueryTris(box, triData, flags);
}

// VERIFY: 457f7c03 auto
// OFFSET: 0x0077F350
uint32_t World::GetIntersectingDoodadModels(CM2Model** models, uint32_t maxModels, const CAaBox& box, uint32_t flags) {
    return CMap::QueryIntersectingModels(models, maxModels, box, flags);
}

// VERIFY: fbdca5c7 auto
// OFFSET: 0x0077F500
void World::ProjectTextureCallback(const CAaBox& box, const CImVector& color, int32_t index, void* param, BOOL forceProjection) {
    if (forceProjection || (CWorld::enables2 & Enable_ProjectedTextures)) {
        ProjectTex2dDrawShaderEffect(box, color, WORLD_QUERY_RENDER_MASK, index ? PROJECT_TEX_MATERIAL_COLOR : PROJECT_TEX_NONE, 0.4f);
    }
}

// VERIFY: 7b66e8de auto
// OFFSET: 0x0077FE20
void World::ObjectSetAlwaysExterior(CMapBaseObj* baseObj, BOOL enable) {
    STORM_ASSERT(baseObj);

    if (enable) {
        baseObj->flags = static_cast<MapObjFlag>(baseObj->flags | MAPOBJ_FLAG_NO_MAPOBJ_LINK);
    } else {
        baseObj->flags = static_cast<MapObjFlag>(baseObj->flags & ~MAPOBJ_FLAG_NO_MAPOBJ_LINK);
    }
}

// VERIFY: 4870d850 manual
// OFFSET: 0x0077FE40
int32_t World::ObjectMoveDoodads(CMapBaseObj* source, uint16_t doodadSet, CMapBaseObj* target, uint16_t targetDoodadSet) {
    if (!(source->GetType() & CMapBaseObj::Type_MapObjDef) || !(source->flags & MAPOBJ_FLAG_PREPARED) || !(target->GetType() & CMapBaseObj::Type_MapObjDef) || !(target->flags & MAPOBJ_FLAG_PREPARED)) {
        return 0;
    }

    return CMapObjDef::MoveDoodadDefs(static_cast<CMapObjDef*>(source), doodadSet, static_cast<CMapObjDef*>(target), targetDoodadSet);
}

// VERIFY: dcda60dd auto
// OFFSET: 0x0077FE80
void World::ObjectSetDoodadEmittersIgnoresDistance(CMapBaseObj* object, BOOL ignore, uint16_t doodadSet) {
    if (object->GetType() & CMapBaseObj::Type_MapObjDef) {
        CMapObjDef::SetDoodadEmittersIgnoresDistance(static_cast<CMapObjDef*>(object), ignore, doodadSet);
    }
}

// VERIFY: 35100e77 auto
// OFFSET: 0x0077FEA0
void World::ObjectSetDoodadsEnabled(CMapBaseObj* object, BOOL enable, uint16_t doodadSet) {
    if (object->GetType() & CMapBaseObj::Type_MapObjDef) {
        CMapObjDef::SetDoodadsEnabled(static_cast<CMapObjDef*>(object), enable, doodadSet);
    }
}

// VERIFY: 2c7a8fa7 auto
// OFFSET: 0x0077FEC0
void World::ObjectSetSequence(CMapEntity* baseObj, uint32_t sequence, int32_t unknown3, int32_t specialDoodadSet) {
    STORM_ASSERT(baseObj);

    if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
        reinterpret_cast<CMapObjDef*>(baseObj)->SetSequence(sequence, unknown3, static_cast<uint16_t>(specialDoodadSet));
    } else if (baseObj->GetType() & CMapBaseObj::Type_DoodadDef) {
        STORM_ASSERT(specialDoodadSet==0);

        if (baseObj->model) {
            baseObj->model->SetBoneSequence(M2_KEY_BONE_NONE, sequence, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);
        }
    }
}

// VERIFY: e33527b6 auto
// OFFSET: 0x0077FF60
void World::ObjectSetEventCallback(CMapBaseObj* baseObj, void (*callback)(CM2Model* model, uint32_t boneId, uint32_t eventId, uint32_t data, const C3Vector* position, uint32_t time, uint64_t param), uint64_t param, uint16_t specialDoodadSet) {
    STORM_ASSERT(baseObj);

    if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
        static_cast<CMapObjDef*>(baseObj)->SetEventCallback(callback, param, specialDoodadSet);
    } else if (baseObj->GetType() & CMapBaseObj::Type_DoodadDef) {
        STORM_ASSERT(specialDoodadSet==0);
        CM2Model* model = static_cast<CMapDoodadDef*>(baseObj)->model;

        if (model) {
            model->SetEventCallback(callback, param);
        }
    }
}

// VERIFY: 341fb3f3 auto
// OFFSET: 0x00780130
void World::ObjectGetExtents(CMapBaseObj* baseObj, CAaBox* extents) {
    STORM_ASSERT(baseObj);

    if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(baseObj);
        STORM_ASSERT(mapObjDef->mapObj);
        mapObjDef->mapObj->GetBounds(extents);
    } else if (baseObj->GetType() & CMapBaseObj::Type_DoodadDef) {
        *extents = static_cast<CMapDoodadDef*>(baseObj)->model->GetBoundingBox();
    }
}

// VERIFY: aa9498a7 auto
// OFFSET: 0x00780190
int32_t World::ObjectIsWMO(CMapBaseObj* baseObj) {
    STORM_ASSERT(baseObj);

    return baseObj->GetType() & CMapBaseObj::Type_MapObjDef;
}

// VERIFY: 740254e1 auto
// OFFSET: 0x007801A0
void World::ObjectEnableCollision(CMapBaseObj* baseObj, BOOL enable) {
    STORM_ASSERT(baseObj);

    if (enable) {
        baseObj->flags = static_cast<MapObjFlag>(baseObj->flags & ~MAPOBJ_FLAG_NO_HITTEST);
    } else {
        baseObj->flags = static_cast<MapObjFlag>(baseObj->flags | MAPOBJ_FLAG_NO_HITTEST);
    }
}

// VERIFY: b8f47c0c auto
// OFFSET: 0x007801C0
void World::ObjectSetShadow(CMapEntity* entity, uint32_t shadow, uint32_t mask) {
    STORM_ASSERT(entity);
    STORM_ASSERT(entity->GetType() & (CMapBaseObj::Type_Entity | CMapBaseObj::Type_DoodadDef));

    if (mask & MAP_OBJECT_CREATE_FLAG_COLLIDABLE) {
        entity->staticFlags = (entity->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_COLLIDABLE) | ((shadow & MAP_OBJECT_CREATE_FLAG_COLLIDABLE) ? MAP_STATIC_FLAGS::MAP_STATIC_FLAG_COLLIDABLE : 0u);
    }

    if (mask & MAP_OBJECT_CREATE_FLAG_NO_BLOB_SHADOW) {
        entity->staticFlags = (entity->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_CAST_BLOB_SHADOW) | (!(shadow & MAP_OBJECT_CREATE_FLAG_NO_BLOB_SHADOW) ? MAP_STATIC_FLAGS::MAP_STATIC_FLAG_CAST_BLOB_SHADOW : 0u);
    }

    if (mask & MAP_OBJECT_CREATE_FLAG_ALWAYS_ANIMATE) {
        entity->staticFlags = (entity->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE) | ((shadow & MAP_OBJECT_CREATE_FLAG_ALWAYS_ANIMATE) ? MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE : 0u);
    }

    if (mask & MAP_OBJECT_CREATE_FLAG_LINK_MULTIPLE_WMO_GROUPS) {
        entity->staticFlags = (entity->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LINK_MULTIPLE_WMO_GROUPS) | ((shadow & MAP_OBJECT_CREATE_FLAG_LINK_MULTIPLE_WMO_GROUPS) ? MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LINK_MULTIPLE_WMO_GROUPS : 0u);
    }

    if (mask & MAP_OBJECT_CREATE_FLAG_UNKNOWN_5) {
        if (shadow & MAP_OBJECT_CREATE_FLAG_UNKNOWN_5) {
            entity->flags = static_cast<MapObjFlag>(entity->flags | MAPOBJ_FLAG_SHADOW_20000);
        } else {
            entity->flags = static_cast<MapObjFlag>(entity->flags & ~MAPOBJ_FLAG_SHADOW_20000);
        }
    }
}

// VERIFY: 4aa10153 manual
// OFFSET: 0x00780240
void CMap::ObjectUpdate(CMapEntity* baseObj, C44Matrix& mat, CAaBox& box, CAaSphere& sphere, C3Vector& vec, bool skipEntityUpdate, uint32_t splitBodyBone) {
    STORM_ASSERT(baseObj);
    STORM_ASSERT(baseObj->GetType() & CMapBaseObj::Type_Entity);

    C3Vector position = { mat.d0, mat.d1, mat.d2 };
    float scale = CMath::sqrt_(mat.a2 * mat.a2 + (mat.a1 * mat.a1 + mat.a0 * mat.a0));
    C3Vector vec2 = vec * mat;
    float radius = 0.0f;
    CAaBox bbox(position, position);
    C3Vector center = position;

    if (sphere.r > 0.001f) {
        radius = scale * sphere.r;
        center = sphere.c * mat;
    }

    if (box.IsValid()) {
        bbox = CAaBox::Transform(box, mat);
    }

    C3Vector positionDelta = baseObj->position - position;
    C3Vector vec2Delta = baseObj->visCenter - vec2;
    C3Vector bottomDelta = baseObj->bbox.b - bbox.b;
    C3Vector topDelta = baseObj->bbox.t - bbox.t;
    C3Vector centerDelta = baseObj->sphere.c - center;
    float radiusDelta = baseObj->sphere.r - radius;

    baseObj->position = position;
    baseObj->visCenter = vec2;
    baseObj->bbox = bbox;
    baseObj->scale = scale;
    baseObj->sphere.c = center;
    baseObj->sphere.r = radius;
    baseObj->splitBodyBone = splitBodyBone;

    if (positionDelta.SquaredMag() > 0.000001f || vec2Delta.SquaredMag() > 0.0001f || bottomDelta.SquaredMag() > 0.0001f || topDelta.SquaredMag() > 0.0001f || centerDelta.SquaredMag() > 0.0001f || radiusDelta > 0.0001f) {
        if (!skipEntityUpdate) {
            CMap::UpdateEntity(baseObj);
        }
    }
}

// VERIFY: d0b5cfbd manual
// OFFSET: 0x00781500
void World::Preload(const C3Vector& position, BOOL showLoading) {
    World::PrepareAreaOfInterest(position);
    s_preloadX = FLT_MAX;
    s_preloadY = FLT_MAX;
    CWorld::gbChunkRectOld = CWorld::gbChunkRect;
    s_preloadCount = 0;

    if (showLoading) {
        World::s_loadProgressCallback = LoadingScreenWorldCallback;
        World::s_loadProgressParam = nullptr;
        AsyncFileReadSetProgressCallback(LoadingScreenAsyncCallback, nullptr);
        LoadingScreenEnable(s_mapId, 1);
    }

    CMap::Preload();

    if (showLoading) {
        World::s_loadProgressCallback = nullptr;
        World::s_loadProgressParam = nullptr;
        AsyncFileReadSetProgressCallback(nullptr, nullptr);
        LoadingScreenDisable();
    }
}

// VERIFY: a7db51a8 manual
// OFFSET: 0x007815C0
void World::Update(const C3Vector& position) {
    CWorld::gbChunkRectOld = CWorld::gbChunkRect;
    World::PrepareAreaOfInterest(position);
    CMap::PrepareUpdate(false);
}

// VERIFY: 6f30b112 auto
// OFFSET: 0x007819C0
uint64_t World::QueryObjectParentParam64(CMapBaseObj* entity) {
    STORM_ASSERT(entity);
    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);

    CMapBaseObjLink* link = entity->m_parentLinkList.Head();

    if (!link) {
        return 0;
    }

    CMapBaseObj* parent = link->ref;

    if (!parent || !(parent->GetType() & CMapBaseObj::Type_MapObjDefGroup)) {
        return 0;
    }

    return static_cast<CMapObjDef*>(parent->m_parentLinkList.Head()->ref)->objectGuid.m_guid;
}

// VERIFY: 75ab3dc4 manual
// OFFSET: 0x00781A10
CMapEntity* CMap::ObjectCreate(CM2Model* model, MAP_OBJECT_FUNC func, void* funcParam, uint64_t param64, uintptr_t param32, uint32_t flags) {
    STORM_ASSERT(CMap::bActive);

    CMapEntity* entity = CMap::AllocEntity((flags >> MAP_OBJECT_CREATE_MULTIPLE_GROUPS_SHIFT) & 0x1);
    STORM_ASSERT(entity);
    entity->model = model;
    entity->funcParam64 = param64;
    entity->funcParam32 = param32;
    entity->position = C3Vector(10000000.0f, 10000000.0f, 10000000.0f);
    entity->diffuseLightScale = 1.0f;
    entity->visCenter = C3Vector(10000000.0f, 10000000.0f, 10000000.0f);
    entity->targetDiffuseLightScale = 1.0f;
    entity->AddType(CMapBaseObj::Type_UserCreated);
    entity->staticFlags = (entity->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_CREATE_CLEAR_MASK) | MapStaticFlagsFromObjectCreateFlags(flags);
    entity->flags = MAPOBJ_FLAG_NONE;
    entity->m_func = nullptr;
    entity->unused_00B4 = 0;

    if (flags & MAP_OBJECT_CREATE_FLAG_UNKNOWN_5) {
        entity->flags = MAPOBJ_FLAG_SHADOW_20000;
    }

    C3Vector ambient = CMap::s_mapLight->light.m_ambColor;
    CImVector color;
    color.b = static_cast<uint8_t>(static_cast<int32_t>(ambient.z > 0.0f ? (ambient.z < 1.0f ? ambient.z * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.g = static_cast<uint8_t>(static_cast<int32_t>(ambient.y > 0.0f ? (ambient.y < 1.0f ? ambient.y * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.r = static_cast<uint8_t>(static_cast<int32_t>(ambient.x > 0.0f ? (ambient.x < 1.0f ? ambient.x * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.a = 0xFF;
    entity->targetAmbientColor = color;
    entity->m2AmbientColor = color;

    if (entity->model) {
        if (!SStrCmpI(s_invisibleStalkerModel, model->m_shared->m_fileNameWithoutPath, STORM_MAX_STR)) {
            entity->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INVISIBLE_STALKER;
        }

        entity->model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
        entity->model->m_lightingArg = entity;
        entity->model->m_refCount++;
    }

    entity->m_func = func;
    entity->funcParam = funcParam;
    return entity;
}

// VERIFY: 6292bfdd auto
// OFFSET: 0x00782350
void World::ObjectSetModel(CMapEntity* entity, CM2Model* model) {
    if (entity->model) {
        entity->model->m_lightingCallback = nullptr;
        entity->model->m_lightingArg = nullptr;
        entity->model->Release();
    }

    entity->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INVISIBLE_STALKER;
    entity->model = model;

    if (!model) {
        return;
    }

    if (!SStrCmpI(s_invisibleStalkerModel, model->m_shared->m_fileNameWithoutPath, STORM_MAX_STR)) {
        entity->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INVISIBLE_STALKER;
    }

    entity->model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
    entity->model->m_lightingArg = entity;
    entity->model->m_refCount++;
}

// VERIFY: 0a8e296f manual
// OFFSET: 0x00782560
bool CMap::QueryAreaId(CMapEntity* entity, uint32_t& areaId) {
    if (CMap::bDungeon) {
        const MapRec* mapRec = g_mapDB.GetRecord(s_mapId);
        STORM_ASSERT(mapRec);
        int32_t areaTableId = mapRec->m_areaTableID;

        if (!areaTableId) {
            return false;
        }

        areaId = areaTableId;
        return true;
    }

    if (!entity) {
        return false;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    CMapBaseObjLink* parentLink = entity->m_parentLinkList.Head();

    if (parentLink) {
        if (parentLink->ref->GetType() & CMapBaseObj::Type_Chunk) {
            areaId = static_cast<CMapChunk*>(parentLink->ref)->areaId;
            return true;
        }

        CMapObjDef* mapObjDef;

        while (true) {
            STORM_ASSERT(parentLink->ref->GetType() & CMapBaseObj::Type_MapObjDefGroup);
            CMapBaseObj* ref = parentLink->ref;
            mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);

            if (!(mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT)) {
                break;
            }

            parentLink = entity->m_parentLinkList.Next(parentLink);

            if (!parentLink) {
                areaId = CMap::QueryAreaIdTerrain(&entity->position);
                return true;
            }
        }

        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(parentLink->ref);
        STORM_ASSERT(mapObjDefGroup);
        CMapObjGroup* group = mapObjDef->mapObj->GetGroup(mapObjDefGroup->groupNum, 0);
        WMOAreaTableRec* rec = GetWMOAreaRec(mapObjDef->mapObj->header->wmoID, mapObjDef->nameSet, group->wmoGroupId);

        if (rec && rec->m_areaTableID) {
            areaId = rec->m_areaTableID;
            return true;
        }
    }

    areaId = CMap::QueryAreaIdTerrain(&entity->position);
    return true;
}

// VERIFY: f8350d49 manual
// OFFSET: 0x00782680
void CWorld::ObjectDestroy(CMapBaseObj* object) {
    CMapBaseObjLink* link = object->m_parentLinkList.Head();

    while (link) {
        CMapBaseObjLink* next = object->m_parentLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    uint16_t type = object->GetType();
    object->ReleaseRef();

    if (type & CMapBaseObj::Type_MapObjDef) {
        CMap::PurgeMapObjDef(static_cast<CMapObjDef*>(object));
    } else if (type & CMapBaseObj::Type_DoodadDef) {
        CMapDoodadDef::Purge(static_cast<CMapDoodadDef*>(object));
    }
}

// VERIFY: cc711ea7 manual
// OFFSET: 0x007826E0
void World::ObjectDestroy(CMapEntity* baseObj) {
    STORM_ASSERT(baseObj);

    CMapBaseObjLink* link = baseObj->m_parentLinkList.Head();

    while (link) {
        CMapBaseObjLink* next = baseObj->m_parentLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    if (baseObj->model && baseObj->model->m_attachParent) {
        baseObj->model->DetachFromParent();
    }

    CMap::FreeEntity(baseObj);
}

// VERIFY: a4bfc150 manual
// OFFSET: 0x00780860
void World::PrepareAreaOfInterest(const C3Vector& position
#ifdef WOWDECOMP_TOOL_FEATURES
    , const WorldStreamingView* streaming
#endif
) {
    World::s_currentWorldPos = position;

#ifdef WOWDECOMP_TOOL_FEATURES
    CSimpleCamera* camera = streaming ? streaming->m_camera : World::GetViewCamera();
#else
    CGCamera* camera = CGWorldFrame::GetActiveCamera();
#endif
    float farZ = camera->m_clipRange.h;
    float nearZ = camera->m_clipRange.l;
    float fov = camera->FOV();

    C44Matrix projection;
#ifdef WOWDECOMP_TOOL_FEATURES
    if (streaming) {
        farZ = streaming->m_farClip;
    }
#endif
    GxuXformCreateProjection_Exact(fov * 0.6f, camera->m_aspect, nearZ, farZ, projection);

    C44Matrix view;
    GxXformView(view);

    C3Vector corners[8];
    GxuXformCalcFrustumCorners(view, projection, corners);

    float distance = CMath::sqrt_(corners[7].z * corners[7].z + corners[7].y * corners[7].y + corners[7].x * corners[7].x);
    float farClip = World::farClip;
    float streamDistance;

    if (farClip > distance) {
        streamDistance = farClip * 1.25f;
    } else if (farClip + farClip < distance) {
        streamDistance = farClip + farClip;
    } else {
        streamDistance = distance;
    }

    CWorld::s_groupAreaOfInterest.b = C3Vector(position.x - 150.0f, position.y - 150.0f, position.z - 150.0f);
    CWorld::s_groupAreaOfInterest.t = C3Vector(position.x + 150.0f, position.y + 150.0f, position.z + 150.0f);
    CWorld::s_objectAreaOfInterest.b = C3Vector(position.x - farClip, position.y - farClip, position.z - farClip);
    CWorld::s_objectAreaOfInterest.t = C3Vector(position.x + farClip, position.y + farClip, position.z + farClip);
#ifdef WOWDECOMP_TOOL_FEATURES
    if (streaming) {
        CWorld::s_objectAreaOfInterest.b.z = fminf(CWorld::s_objectAreaOfInterest.b.z, streaming->m_objectMinZ);
    }
#endif

    int32_t radius = 1 - static_cast<int32_t>(streamDistance * -OO_COORD_TO_CHUNK);
    int32_t chunkX = static_cast<int32_t>(-(position.x - HALF_WORLD_SIZE) * OO_COORD_TO_CHUNK);
    int32_t chunkY = static_cast<int32_t>(-(position.y - HALF_WORLD_SIZE) * OO_COORD_TO_CHUNK);

    if (SFile::IsTrial()) {
        StreamingSetAreaOfInterest(chunkY, chunkX);
    }

    CWorld::chunkRect.minX = (chunkY - radius) & ~1;
    CWorld::chunkRect.maxX = ((chunkY + radius) & ~1) + 1;
    CWorld::chunkRect.minY = (chunkX - radius) & ~1;
    CWorld::chunkRect.maxY = ((chunkX + radius) & ~1) + 1;

    CWorld::gbChunkRect.minX = CWorld::chunkRect.minX - 2;
    CWorld::gbChunkRect.minY = CWorld::chunkRect.minY - 2;
    CWorld::gbChunkRect.maxY = CWorld::chunkRect.maxY + 2;
    CWorld::gbChunkRect.maxX = CWorld::chunkRect.maxX + 2;

    if (CWorld::gbChunkRect.maxX - chunkY < 8) {
        int32_t grow = 8 - (CWorld::gbChunkRect.maxX - chunkY);
        CWorld::gbChunkRect.minY = (CWorld::gbChunkRect.minY - grow) & ~1;
        CWorld::gbChunkRect.maxX = ((CWorld::gbChunkRect.maxX + grow) & ~1) + 1;
        CWorld::gbChunkRect.maxY = ((CWorld::gbChunkRect.maxY + grow) & ~1) + 1;
        CWorld::gbChunkRect.minX = (CWorld::gbChunkRect.minX - grow) & ~1;
    }

#ifdef WOWDECOMP_TOOL_FEATURES
    // Tool features: the editor's whole terrain tiles, loaded and drawn without the margin around them.
    if (const WorldEditView* editorView = WorldEditGetView(); editorView && editorView->m_useTerrainTiles) {
        CWorld::chunkRect = editorView->m_terrainChunkRect;
        CWorld::gbChunkRect = editorView->m_terrainChunkRect;
    }
#endif

    if (CWorld::chunkRect.minX < 0) {
        CWorld::chunkRect.minX = 0;
    }

    if (CWorld::chunkRect.maxX >= MAP_CHUNKS_PER_MAP_AXIS) {
        CWorld::chunkRect.maxX = MAP_CHUNKS_PER_MAP_AXIS - 1;
    }

    if (CWorld::chunkRect.minY < 0) {
        CWorld::chunkRect.minY = 0;
    }

    if (CWorld::chunkRect.maxY >= MAP_CHUNKS_PER_MAP_AXIS) {
        CWorld::chunkRect.maxY = MAP_CHUNKS_PER_MAP_AXIS - 1;
    }

    if (CWorld::gbChunkRect.minX < 0) {
        CWorld::gbChunkRect.minX = 0;
    }

    if (CWorld::gbChunkRect.maxX >= MAP_CHUNKS_PER_MAP_AXIS) {
        CWorld::gbChunkRect.maxX = MAP_CHUNKS_PER_MAP_AXIS - 1;
    }

    if (CWorld::gbChunkRect.minY < 0) {
        CWorld::gbChunkRect.minY = 0;
    }

    if (CWorld::gbChunkRect.maxY >= MAP_CHUNKS_PER_MAP_AXIS) {
        CWorld::gbChunkRect.maxY = MAP_CHUNKS_PER_MAP_AXIS - 1;
    }
}

// VERIFY: fa04a252 auto
// OFFSET: 0x00780640
C3Vector* World::GetCamPos() {
    return &CWorldScene::s_activeWorldView;
}

#ifdef WOWDECOMP_TOOL_FEATURES
CSimpleCamera* World::GetViewCamera() {
    if (const WorldEditView* editorView = WorldEditGetView()) {
        return editorView->m_camera;
    }
    return CGWorldFrame::GetActiveCamera();
}

void World::GetViewCameraPosition(C3Vector* position) {
    if (const WorldEditView* editorView = WorldEditGetView()) {
        *position = editorView->m_camera->m_position;
        return;
    }
    if (!CGWorldFrame::GetActiveCamera()) {
        *position = *World::GetCamPos();
        return;
    }
    CGWorldFrame::GetCameraPosition(position);
}
#endif

// VERIFY: 21d7eb14 auto
// OFFSET: 0x00780650
C3Vector* CWorldScene::GetCamTarget() {
    return &CWorldScene::camTarget;
}

// VERIFY: 8e7667d1 auto
// OFFSET: 0x00780660
void CWorld::SetShadowColor(const CImVector& color) {
    if (CWorld::shadowColor != *reinterpret_cast<const uint32_t*>(&color)) {
        for (CImVector* pixel = s_shadowModPixels; pixel < s_shadowModPixels + 64; pixel++) {
            *pixel = color;
        }

        if (!CWorld::shadowModTexture) {
            CWorld::shadowModTexture = TextureCreate(GxTex_2d, 8, 8, 0, GxTex_Argb4444, GxTex_Argb8888, CGxTexFlags(), s_shadowModPixels, UpdateShadowGxTex, "CWorld::shadowMod", 0);
        }

        GxTexUpdate(TextureGetGxTex(CWorld::shadowModTexture, 1, nullptr), 0, 0, 8, 8, 1);
    }

    CWorld::shadowColor = *reinterpret_cast<const uint32_t*>(&color);
}

// VERIFY: bf7ac74d auto
// OFFSET: 0x00780710
void World::SetDetailDoodadDensity(int32_t density) {
    if (World::s_detailDoodadDensity != density) {
        World::s_detailDoodadDensity = density;
        CDetailDoodad::s_bPoolsDirty = 1;
    }
}

// VERIFY: 542dd26b auto
// OFFSET: 0x00780730
void World::SetDetailDoodadDist(float dist) {
    if (dist != CWorld::detailDoodadDist) {
        CWorld::detailDoodadDist = dist;
        CDetailDoodad::s_bPoolsDirty = 1;
        World::groundEffectDistValueSqr = dist * dist;
    }
}

// VERIFY: 5f5281b3 auto
// OFFSET: 0x00780770
float World::ValidateFarClip(float farClip, int32_t mapID) {
#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* editorView = WorldEditGetView(); editorView && editorView->OverridesGame()) {
        return fminf(fmaxf(farClip, editorView->m_minFarClip), editorView->m_maxFarClip);
    }
#endif
    float maxFarClip = 4750.0f / 3.0f;

    if (mapID < MAP_EXPANSION01 || mapID == MAP_UTGARDE_PINNACLE || mapID == MAP_HELLFIRE_RAMPART) {
        if (!CWorldParam::cvar_farClipOverride || CWorldParam::cvar_farClipOverride->m_intValue < 1) {
            maxFarClip = 2375.0f / 3.0f;
        }
    } else if (OsGetPhysicalMemory() <= 0x40000000) {
        maxFarClip = 2375.0f / 3.0f;
    }

    if (farClip < 550.0f / 3.0f) {
        return 550.0f / 3.0f;
    }

    if (farClip <= maxFarClip) {
        return farClip;
    }

    return maxFarClip;
}

// VERIFY: 1f595043 auto
// OFFSET: 0x00780800
void World::SetFarClip(float farClip) {
    float validated = World::ValidateFarClip(farClip, s_mapId);

    if (World::farClip != validated) {
        World::s_prevFarClip = World::farClip;
        World::farClip = validated;
        CMapRenderChunk::SetDirty();
        World::s_nearClip = 0.2f;
        CMapObj::bPoolsDirty = 1;
        World::s_texCacheDirty = 1;
    }
}

// VERIFY: 833d137a auto
// OFFSET: 0x00781430
void CWorld::LoadMap(const char* mapName, C3Vector* position, int32_t zoneID, int32_t unused4
#ifdef WOWDECOMP_TOOL_FEATURES
    , const WorldStreamingView* streaming
#endif
) {
    STORM_ASSERT(mapName);

    World::farClip = World::ValidateFarClip(CWorldParam::cvar_farClip->m_floatValue, zoneID);
    World::s_nearClip = 0.2f;
    World::s_prevFarClip = World::farClip;

    if (SFile::IsTrial()) {
        StreamingSetMapId(zoneID);
    }

#ifdef WOWDECOMP_TOOL_FEATURES
    World::PrepareAreaOfInterest(*position, streaming);
#else
    World::PrepareAreaOfInterest(*position);
#endif
    CWorld::gbChunkRectOld = CWorld::gbChunkRect;
    CMap::Load(mapName, zoneID);

    int32_t shaders = 1;

    if (!(CWorld::enables2 & Enable_VertexShader) || !(CWorld::enables & Enables::Enable_PixelShaders)) {
        shaders = 0;
    }

    Liquid::SetShadersEnabled(shaders);
    Liquid::SetSpecularEnabled(CMap::enableSpecular);
    Liquid::CMaterialBank::Destroy();
}

// VERIFY: 5c8f2417 manual
// OFFSET: 0x00781610
void CWorldScene::ApplyFogState() {
    DayNight::DNInfo* info = DayNight::GetInfo();

    if (!g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Vertex]) {
        GxRsSet(GxRs_FogStart, info->fog.start);
        GxRsSet(GxRs_FogEnd, info->fog.end);
    }

    GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&info->fog.color));
}

// VERIFY: bc9ebd69 manual
// OFFSET: 0x007816F0
void DayNight::Update(int32_t reset, const C3Vector* cameraPos) {
    float glare = 0.0f;
    DNInfo* info = DayNight::GetInfo();
    int32_t fogMode = static_cast<uint32_t>(g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Vertex]) > GxShVS_vs_1_1;

    if (s_mapId < MAP_EXPANSION01) {
        fogMode = 0;
    }

    DayNight::SetFogMode(fogMode);
    info->ClearZoneLights();

    if (cameraPos) {
        DayNight::FindAndAddZoneLight(cameraPos);
    }

    if (reset) {
        if (cameraPos) {
            info->cameraPos = *cameraPos;
        }

        DayNight::ResetFogAccumulators(true);
        DayNight::ClearLightFlag(DayNight::LIGHT_FLAG_BIT_ECLIPSE);
    } else {
        glare = DayNight::g_sunGlare.m_screenGlow * 0.35f;

        if (glare == 0.0f) {
            DayNight::ClearLightFlag(DayNight::LIGHT_FLAG_BIT_ECLIPSE);
        }
    }

    DayNight::UpdateLighting();
#ifdef WOWDECOMP_TOOL_FEATURES
    // Tool features: the world editor's fixed lights (WorldEditHooks.h).
    WorldEditApplyLights(info);
#endif
    DayNight::g_clouds.Update();
    DayNight::UpdateStars();
    DayNight::UpdateFog();
    CWorld::SetShadowColor(info->shadowColor);

    uint8_t scale = CMath::ftol_round_0_255_((1.0f - glare) * 255.0f);
    CImVector& ambient = info->light1.ambient;
    ambient.r = static_cast<uint8_t>((scale * ambient.r + 255) >> 8);
    ambient.g = static_cast<uint8_t>((scale * ambient.g + 255) >> 8);
    ambient.b = static_cast<uint8_t>((scale * ambient.b + 255) >> 8);
    CImVector& diffuse = info->light1.diffuse;
    diffuse.r = static_cast<uint8_t>((scale * diffuse.r + 255) >> 8);
    diffuse.g = static_cast<uint8_t>((scale * diffuse.g + 255) >> 8);
    diffuse.b = static_cast<uint8_t>((scale * diffuse.b + 255) >> 8);

    CM2Light& light = CMap::s_mapLight->light;
    light.SetDirection(info->light1.dir);
    light.m_ambColor = C3Vector(ambient.r * (1.0f / 255.0f), ambient.g * (1.0f / 255.0f), ambient.b * (1.0f / 255.0f));
    light.m_dirColor = C3Vector(diffuse.r * (1.0f / 255.0f), diffuse.g * (1.0f / 255.0f), diffuse.b * (1.0f / 255.0f));
    const CImVector& sun = info->bands.sunCloudColors[0];
    light.m_specColor = C3Vector(sun.r * (1.0f / 255.0f), sun.g * (1.0f / 255.0f), (1.0f / 255.0f) * sun.b);
    DayNight::SetFogMode(0);
}

// VERIFY: f80e8676 manual
// OFFSET: 0x00782E40
void CWorldScene::ClearObjectFadeoutList() {
    SWModelFadeout* fadeout = s_fadeoutList.Head();

    while (!s_fadeoutList.IsEnd(fadeout)) {
        SWModelFadeout* next = s_fadeoutList.RawNext(fadeout);

        World::ObjectDestroy(fadeout->m_entity);
        fadeout->m_entity = nullptr;
        fadeout->m_link.Unlink();
        s_fadeoutDataPool.LinkToTail(fadeout);

        fadeout = next;
    }
}

// VERIFY: ca15b88d auto
// OFFSET: 0x00783180
void World::UnloadMap() {
    CWorldScene::ClearObjectFadeoutList();

    if (CMap::bActive) {
        CMap::Unload();
    }

    CWorldScene::s_viewerMapObjDef = nullptr;
}

// VERIFY: 940255f7 manual
// OFFSET: 0x007831A0
void CWorld::Update(C3Vector* camPos, C3Vector* camTarget, C3Vector* position
#ifdef WOWDECOMP_TOOL_FEATURES
    , const WorldStreamingView* streaming
#endif
) {
    CWorld::UpdateTextureCacheBudget();

    profTimes[profIdx] = FrameTime::s_tickTimeSec;

    if (profIdx++ == 29) {
        profIdx = 0;
    }

    CWorld::gbChunkRectOld = CWorld::gbChunkRect;
#ifdef WOWDECOMP_TOOL_FEATURES
    World::PrepareAreaOfInterest(*position, streaming);
#else
    World::PrepareAreaOfInterest(*position);
#endif

    int32_t maxX = CWorld::gbChunkRectOld.maxX < CWorld::gbChunkRect.maxX ? CWorld::gbChunkRectOld.maxX : CWorld::gbChunkRect.maxX;
    int32_t maxY = CWorld::gbChunkRectOld.maxY < CWorld::gbChunkRect.maxY ? CWorld::gbChunkRectOld.maxY : CWorld::gbChunkRect.maxY;
    int32_t minX = CWorld::gbChunkRectOld.minX > CWorld::gbChunkRect.minX ? CWorld::gbChunkRectOld.minX : CWorld::gbChunkRect.minX;
    int32_t minY = CWorld::gbChunkRectOld.minY > CWorld::gbChunkRect.minY ? CWorld::gbChunkRectOld.minY : CWorld::gbChunkRect.minY;

    if (minY < maxY && minX < maxX) {
        CWorld::status.m_chunksChanged = 0;
    } else {
        CWorld::status.m_chunksChanged = 1;
        CShadowCache::s_needsRebuild = 1;
    }

    CWorld::frameCnt++;

    if (s_FrameCntCallback) {
        s_FrameCntCallback();
    }

    for (uint32_t i = 0; i < sizeof(s_texVectSpeed) / sizeof(s_texVectSpeed[0]); i++) {
        World::texVect[i].x = s_texVectSpeed[i].x * FrameTime::s_tickTimeSec + World::texVect[i].x;
        World::texVect[i].y = s_texVectSpeed[i].y * FrameTime::s_tickTimeSec + World::texVect[i].y;

        if (World::texVect[i].x >= 64.0f) {
            World::texVect[i].x = 0.0f;
        }

        if (World::texVect[i].y >= 64.0f) {
            World::texVect[i].y = 0.0f;
        }
    }

    CWorldScene::Update(camPos, camTarget);

    bool prepareAll = true;
    bool preload = false;

    if (World::farClip - World::s_prevFarClip > 10.0f
#ifdef WOWDECOMP_TOOL_FEATURES
        && !streaming
#endif
    ) {
        prepareAll = false;
        preload = true;
    }

    World::s_prevFarClip = World::farClip;

    if (preload) {
        World::s_loadProgressCallback = LoadingScreenWorldCallback;
        World::s_loadProgressParam = nullptr;
        LoadingScreenEnable(s_mapId, true);
        CMap::bPreload = 1;
    }

    CMap::PrepareUpdate(prepareAll);

    if (preload) {
        CMap::bPreload = 0;
        World::s_loadProgressCallback = nullptr;
        World::s_loadProgressParam = nullptr;
        AsyncFileReadSetProgressCallback(nullptr, nullptr);
        LoadingScreenDisable();
    }

    CWorldScene::LocateViewer3();
    DayNight::Update(CWorld::status.m_chunksChanged | CWorld::status.m_prepareAll, camPos);
    CWorld::farFog = DayNight::GetInfo()->fog.end;

    if (!g_theGxDevicePtr->MasterEnable(GxMasterEnable_Fog)) {
        CWorld::farFog = 100000.0f;
    }

    CWorld::status.m_prepareAll = 0;

    if ((CWorld::enables & Enables::Enable_Particulates) && s_liquidTypeId) {
        CWorld::particulate->Update();
    }

    World::s_weather->Update();

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && !s_disableAreaAmbient) {
        uint32_t areaId;
        CMap::QueryAreaId(player->m_worldObject, areaId);
        AreaTableRec* area = g_areaTableDB.GetRecord(areaId);

        if (area) {
            if (!(area->m_flags & AREA_FLAG_SUBZONE_AMBIENT_MULTIPLIER) && area->m_parentAreaID) {
                area = g_areaTableDB.GetRecord(area->m_parentAreaID);
            }

            if (area) {
                float ambient = area->m_ambientMultiplier + area->m_ambientMultiplier + 1.0f;
                float delta = ambient - CMapStaticEntity::s_characterAmbient;

                if (fabsf(delta) > 0.01f && FrameTime::s_tickTimeSec < 1.0f) {
                    ambient = CMapStaticEntity::s_characterAmbient + FrameTime::s_tickTimeSec * delta;
                }

                CMapStaticEntity::s_characterAmbient = ambient;
            }
        }
    }

    World::s_m2Scene->m_liquidTypeId = s_liquidTypeId;
}

// VERIFY: 1eb0b466 manual
// OFFSET: 0x007837F0
void CWorld::Destroy() {
    CWorldScene::ClearObjectFadeoutList();
    s_fadeoutDataPool.Clear();
    CWorldParam::Destroy();
    CMap::Destroy();
    CWorldScene::Destroy();

    if (CWorld::shadowModTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(CWorld::shadowModTexture));
    }

    CWorld::shadowModTexture = nullptr;

    if (g_BspDigestCache) {
        CAaBspDigestCache* cache = g_BspDigestCache;
        cache->Reset();
        SMemFree(cache, "delete", SLOG_FUNCTION, 0);
    }

    g_BspDigestCache = nullptr;

    if (CWorld::particulate) {
        Particulate* particulate = CWorld::particulate;
        particulate->~Particulate();
        SMemFree(particulate, "delete", SLOG_FUNCTION, 0);
    }

    if (World::s_weather) {
        Weather* weather = World::s_weather;
        weather->~Weather();
        SMemFree(weather, "delete", SLOG_FUNCTION, 0);
    }

    for (uint32_t i = 0; i < s_unk_CD77B8.Count(); i++) {
        if (s_unk_CD77B8[i]) {
            s_unk_CD77B8[i]->Release();
        }
    }

    s_unk_CD77B8.SetCount(0);

    if (s_unk_CD7734) {
        s_unk_CD7734->Release();
    }

    if (s_unk_CD7738) {
        s_unk_CD7738->Release();
    }

    if (World::s_m2Scene) {
        World::s_m2Scene->Release();
        World::s_m2Scene = nullptr;
    }

    CShadowCache::Destroy();
    CShadowQuery::FreeBuffers();
}

// VERIFY: 7261c1de manual
// OFFSET: 0x00780F50
void CWorld::Initialize() {
    CWorld::enables |= Enables::Enable_InitialMask;
    CWorld::s_elapsedTimeSec = 0.0f;
    CWorld::frameCnt = 0;
    CWorld::chunkCnt = 0;
    CWorld::s_elapsedTicks = 0;

    if (g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Pixel] > GxShPS_none) {
        CWorld::enables |= Enables::Enable_PixelShaders;
    }

    if (g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Vertex] > GxShVS_none) {
        CWorld::enables2 |= Enable_VertexShader;
    }

    CWorld::m_M2PassMask |= 0x7;
    CWorld::terrainAlphaBitDepth = CWorldParam::cvar_terrainAlphaBitDepth->m_intValue;
    CWorld::shadowMipLevel = CWorldParam::cvar_shadowLevel->m_intValue;
    CWorld::farFog = CWorldParam::cvar_farClip->m_floatValue;
    CWorld::enableLayerCnt = 4;
    CWorld::status.m_chunksChanged = 0;
    CWorld::status.m_prepareAll = 0;
    CWorld::bShowSimpleDoodads = 0;
    CWorld::bLoadSimpleDoodads = 0;
    World::s_m2Scene = M2CreateScene();

    for (uint32_t i = 0; i < 8; i++) {
        World::texVect[i].x = 0.0f;
        World::texVect[i].y = 0.0f;
        World::texVect[i].z = 0.0f;
        World::texVect[i].w = 1.0f;
    }

    World::idMat.Identity();
    CWorld::s_worldPoolUsage = GxPoolUsage_Dynamic;
    CWorld::shadowColor = 0xFFFFFFFF;
    CWorld::detailDoodadAlphaRef = 128;
    CWorld::detailDoodadTest = 0;
    World::groundEffectDistValueSqr = CWorld::detailDoodadDist * CWorld::detailDoodadDist;
    CWorld::shadowMipLevel = CWorldParam::cvar_shadowLevel->m_intValue;

    STORM_ASSERT(World::farClip != 0.0f); // 12213: "farClip != 0.0f"
    STORM_ASSERT(World::s_horizonFarClipScale > 0.99f); // 12213: "s_horizonFarClipScale > 0.99f"

    CShaderEffect::InitShaderSystem(M2GetCacheFlags() & CM2Cache::CACHE_FLAGS::CACHE_GPU_SHADERS, CWorld::enables2 & Enable_HwPcf);
    CShaderEffectManager::AddEffectFile("MapObj.wfx");
    CShaderEffectManager::AddEffectFile("MapObjU.wfx");
    CShaderEffectManager::AddEffectFile("Model2.wfx");
    CShaderEffectManager::AddEffectFile("Particle.wfx");
    CShaderEffectManager::AddEffectFile("ShadowMap.wfx");
    CShadowQuery::Initialize();
    CWorldScene::Initialize();
    CMap::Initialize();

    CWorld::chunkRect = CiRect();
    CWorld::gbChunkRect = CiRect();
    CWorld::gbChunkRectOld = CiRect();

    CWorld::s_groupAreaOfInterest.b.x = 0.0f;
    CWorld::s_groupAreaOfInterest.b.y = 0.0f;
    CWorld::s_groupAreaOfInterest.b.z = 0.0f;
    CWorld::s_groupAreaOfInterest.t.x = 0.0f;
    CWorld::s_groupAreaOfInterest.t.y = 0.0f;
    CWorld::s_groupAreaOfInterest.t.z = 0.0f;
    CWorld::s_objectAreaOfInterest.b.x = 0.0f;
    CWorld::s_objectAreaOfInterest.b.y = 0.0f;
    CWorld::s_objectAreaOfInterest.b.z = 0.0f;
    CWorld::s_objectAreaOfInterest.t.x = 0.0f;
    CWorld::s_objectAreaOfInterest.t.y = 0.0f;
    CWorld::s_objectAreaOfInterest.t.z = 0.0f;

    World::lodMax = 3;
    World::lodMin = 2;

    CWorld::particulate = new (SMemAlloc(sizeof(Particulate), __FILE__, __LINE__, 0)) Particulate(0.027777778f, 30.0f, "Textures\\WaterPoop02.blp");
    World::s_weather = new (SMemAlloc(sizeof(Weather), __FILE__, __LINE__, 0)) Weather();

    World::s_m2Scene->SetProjectTextureCallback(World::ProjectTextureCallback, nullptr);
    World::s_m2Scene->SetProjectPositionCallback(World::ProjectPositionCallback, nullptr);

    ConsoleCommandRegister("showDetailDoodads", CWorld::ConsoleCommand_ShowDetailDoodads, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("maxLOD", CWorld::ConsoleCommand_MaxLOD, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showCull", CWorld::ConsoleCommand_ShowCull, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("setShadow", CWorld::ConsoleCommand_SetShadow, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("waterRipples", CWorld::ConsoleCommand_WaterRipples, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("waterParticulates", CWorld::ConsoleCommand_WaterParticulates, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showShadow", CWorld::ConsoleCommand_ShowShadow, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showLowDetail", CWorld::ConsoleCommand_ShowLowDetail, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showSimpleDoodads", CWorld::ConsoleCommand_ShowSimpleDoodads, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("detailDoodadAlpha", CWorld::ConsoleCommand_DetailDoodadAlpha, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("characterAmbient", CWorld::ConsoleCommand_CharacterAmbient, CATEGORY_GRAPHICS, nullptr);
#ifdef WOWDECOMP_DEBUG_FEATURES
    CWorld::DebugRegisterConsoleCommands();
#endif

    ZonesInitialize();
}

// VERIFY: e7c98865 auto
// OFFSET: 0x00406E90
bool World::IsValidPosition(const C3Vector& position, float margin) {
    return World::IsValidPosition(position.x, position.y, position.z, margin);
}

// VERIFY: 8553e69c auto
// OFFSET: 0x00406DE0
bool World::IsValidPosition(float x, float y, float z, float margin) {
    if (_finite(x) && _finite(y) && _finite(z)) {
        float v4 = -(y - HALF_WORLD_SIZE);
        float v5 = -(x - HALF_WORLD_SIZE);

        if (margin > v4) {
            return 0;
        }

        if (34133.332f - margin > v4 && margin <= v5 && v5 < 34133.332f - margin) {
            return 1;
        }
    }

    return 0;
}



// VERIFY: 91f1484d auto
// OFFSET: 0x0077F8D0
int32_t World::GetFlightBoundsLower(const C3Vector& pos, float* height) {
    return CMap::GetFlightBounds(pos, height, 1);
}




// VERIFY: 581a8753 manual
// OFFSET: 0x00783910
bool World::GetFacets(CAaBox* queryBox, CAaBox* box, FacetData* facets, uint32_t flags, uint32_t* status) {
    facets->facets.SetCount(0);
    facets->facetIds.SetCount(0);
    if (status)
        *status = 0;
    if ((flags & WORLD_QUERY_WALKABLE_ONLY) == 0)
        return CMap::GetFacets(queryBox, box, facets, flags, status) != 0;

    static FacetData facetData;

    facetData.facets.SetCount(0);
    facetData.facetIds.SetCount(0);
    if (!CMap::GetFacets(queryBox, box, &facetData, flags, status))
        return 0;

    for (int32_t i = 0; i < facetData.facets.Count(); i++) {
        if (facetData.facets[i].plane.n.z >= 0.64278764f) {
            facets->facets.Add(1, &facetData.facets[i]);
            facets->facetIds.Add(1, &facetData.facetIds[i]);
        }
    }
    return 1;
}





























#if defined(WOWDECOMP_ASSERTIONS)
// AssertEmpty (inferred).
void CSortTable::AssertEmpty() {
    for (uint32_t i = 0; i < ARRSIZE(visRenderChunkList); i++) {
        for (uint32_t j = 0; j < ARRSIZE(visRenderChunkList[i]); j++) {
            STORM_ASSERT(visRenderChunkList[i][j].Head() == NULL);
        }
    }

    STORM_ASSERT(visDetailDoodadList.Head() == NULL);
    STORM_ASSERT(visMapObjDefGroupList.Head() == NULL);
    STORM_ASSERT(moveableMapObjDefGroupList.Head() == NULL);
    STORM_ASSERT(visMapObjDefGroupLiquidList.Head() == NULL);
    STORM_ASSERT(visEntityList.Head() == NULL);
    STORM_ASSERT(visOccluderList.Head() == NULL);
    STORM_ASSERT(nonVisEntityList.Head() == NULL);
    STORM_ASSERT(visLowDetailAreaList.Head() == NULL);
    STORM_ASSERT(visLowDetailMapObjDefList.Head() == NULL);
}
#endif

// VERIFY: 8a7f0f01 manual
// OFFSET: 0x007A3E40
void World::AddAaBoxFacets(CAaBox* box, FacetData* facets) {
    static const int32_t s_boxTriIndex[36] = { 0, 2, 3, 0, 1, 2, 1, 6, 2, 1, 5, 6, 4, 6, 5, 4, 7, 6, 0, 7, 4, 0, 3, 7, 0, 5, 1, 0, 4, 5, 2, 7, 3, 2, 6, 7 };

    if (box->t.x <= box->b.x || box->t.y <= box->b.y || box->t.z <= box->b.z)
        return;

    uint32_t firstFacet = facets->facets.Count();

    C3Vector corner[8];
    corner[0] = { box->b.x, box->t.y, box->b.z };
    corner[1] = { box->t.x, box->t.y, box->b.z };
    corner[2] = { box->t.x, box->b.y, box->b.z };
    corner[3] = { box->b.x, box->b.y, box->b.z };
    corner[4] = { box->b.x, box->t.y, box->t.z };
    corner[5] = { box->t.x, box->t.y, box->t.z };
    corner[6] = { box->t.x, box->b.y, box->t.z };
    corner[7] = { box->b.x, box->b.y, box->t.z };

    C4Plane plane[6];
    plane[0].From3Pos(corner[0], corner[2], corner[3]);
    plane[1].From3Pos(corner[1], corner[6], corner[2]);
    plane[2].From3Pos(corner[4], corner[6], corner[5]);
    plane[3].From3Pos(corner[0], corner[7], corner[4]);
    plane[4].From3Pos(corner[0], corner[5], corner[1]);
    plane[5].From3Pos(corner[2], corner[7], corner[3]);

    CFacet facet(0.0f);
    for (int32_t i = 0; i < 36; i += 3) {
        facet.plane = plane[i / 6];
        facet.vertices[0] = corner[s_boxTriIndex[i]];
        facet.vertices[1] = corner[s_boxTriIndex[i + 1]];
        facet.vertices[2] = corner[s_boxTriIndex[i + 2]];
        facets->facets.Add(1, &facet);
    }

    uint32_t count = facets->facets.Count();
    facets->facetIds.SetCount(count);
    for (uint32_t i = firstFacet; i < count; i++)
        facets->facetIds[i] = 0;
}

// VERIFY: 215cffa8 manual
// OFFSET: 0x007A6B90
void __stdcall CWorldScene::CalcScreenRectFromVerts(CRect& rect, C3Vector* clippedVerts, uint32_t clippedCount) {
    rect.minX = FLT_MAX;
    rect.maxX = -FLT_MAX;
    rect.maxY = -FLT_MAX;
    rect.minY = FLT_MAX;

    for (uint32_t i = 0; i < clippedCount; i++) {
        if (rect.minX > clippedVerts[i].x)
            rect.minX = clippedVerts[i].x;
        if (rect.maxX < clippedVerts[i].x)
            rect.maxX = clippedVerts[i].x;
        if (rect.minY > clippedVerts[i].y)
            rect.minY = clippedVerts[i].y;
        if (rect.maxY < clippedVerts[i].y)
            rect.maxY = clippedVerts[i].y;
    }
}

// VERIFY: 2d6bb11f manual
// OFFSET: 0x007A8320
void CWorldScene::SetWorldProjection(C44Matrix& mat) {
    if (CShaderEffect::s_enableShaders) {
        CGxMatrixStack& view = g_theGxDevicePtr->m_xforms[GxXform_View];
        C44Matrix viewMatrix;
        viewMatrix = view.m_mtx[view.m_level];
        C44Matrix worldView = mat * viewMatrix;
        worldView = worldView.Transpose();
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 31, reinterpret_cast<const float*>(&worldView), 4);
    }

    GxXformSet(GxXform_World, mat);
}

// VERIFY: 1a7d5728 manual
// OFFSET: 0x0077F0B0
int32_t World::QueryObjectVisible(CMapEntity* entity) {
    if (!entity) {
        return 0;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->culled == CMapStaticEntity::CULL_VISIBLE;
}

// VERIFY: 839ab621 auto
// OFFSET: 0x0077F2E0
void World::TickObject(CMapEntity* entity) {
    entity->Tick();
}

// VERIFY: 8b1b26ac manual
// OFFSET: 0x0077F2F0
void World::ObjectSetHidden(CMapEntity* entity, BOOL hidden) {
    entity->staticFlags = (entity->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN) | ((hidden & 1) ? MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN : 0u);
}

// VERIFY: 8e291dc6 manual
// OFFSET: 0x0077F310
int32_t World::Intersect(const C3Vector& start, const C3Vector& end, C3Vector* hit, float* dist, uint32_t flags, HitTestDebug* debug) {
    STORM_ASSERT(*dist >= 0.0f && *dist <= 1.0f);

    return CMap::Intersect(const_cast<C3Vector*>(&start), const_cast<C3Vector*>(&end), hit, dist, flags, debug);
}

// VERIFY: a1012270 manual
// OFFSET: 0x00780500
void CWorldScene::SetCameraTarget(CMapEntity* entity, WOWGUID transportGuid) {
    CWorldScene::camTargetEntity = entity;

    if (transportGuid) {
        C44Matrix transport;
        MovementGetTransportMtxX(transportGuid, &transport, WOWGUID(), __FILE__, __LINE__);

        if (CWorldScene::camTransportGUID) {
            CWorldScene::camTransportView = transport.AffineInverse() * CWorldScene::camTransportMtx * World::s_m2Scene->m_view;
        } else {
            CWorldScene::camTransportView = World::s_m2Scene->m_view;
        }

        CWorldScene::camTransportMtx = transport;
    } else {
        CWorldScene::camTransportView = World::s_m2Scene->m_view;
    }

    CWorldScene::camTransportGUID = transportGuid;
}


// VERIFY: 28592f1e auto
// OFFSET: 0x00783A40
bool World::GetFacets(CAaBox* box, FacetData* facets, uint32_t flags, uint32_t* status) {
    return World::GetFacets(box, box, facets, flags, status);
}

// VERIFY: 4313dc59 manual
// OFFSET: 0x00782740
uint32_t World::TriDataToFacetData(void* unused, FacetData* facets, WOWGUID guid) {
    uint32_t first = facets->facets.Count();

    for (uint32_t b = 0; b < World::TriData::nBatches; b++) {
        const World::TriData::Batch& batch = World::TriData::GetBatch(b);
        const uint16_t* indices = batch.vertexIndices;

        for (uint32_t f = 0; f < batch.faceCount; f++, indices += 3) {
            CFacet* facet = facets->facets.New();
            const C3Vector& a = batch.GetVertex(indices[0]);
            const C3Vector& b1 = batch.GetVertex(indices[1]);
            const C3Vector& c = batch.GetVertex(indices[2]);
            C3Vector e1 = b1 - a;
            C3Vector e2 = c - a;
            float nx = e1.y * e2.z - e1.z * e2.y;
            float ny = e1.z * e2.x - e2.z * e1.x;
            float nz = e1.x * e2.y - e2.x * e1.y;
            const C44Matrix& m = *batch.matrix;
            facet->plane.n.x = m.c0 * nz + m.b0 * ny + m.a0 * nx;
            facet->plane.n.y = m.c1 * nz + m.b1 * ny + m.a1 * nx;
            facet->plane.n.z = nx * m.a2 + (ny * m.b2 + nz * m.c2);
            facet->vertices[0] = a * m;
            facet->vertices[1] = b1 * m;
            facet->vertices[2] = c * m;
            float lengthSq = facet->plane.n.z * facet->plane.n.z + facet->plane.n.y * facet->plane.n.y + facet->plane.n.x * facet->plane.n.x;

            if (lengthSq == 0.0f) {
                SysMsgPrintf(SYSMSG_ERROR, SYSMSG_FILTER_WORLD, "Found degenerate triangle -- data needs to be fixed\n");
                facet->plane.n.x = 0.0f;
                facet->plane.n.y = 0.0f;
                facet->plane.n.z = 1.0f;
            } else {
                float scale = 1.0f / CMath::sqrt_(lengthSq);
                facet->plane.n.x *= scale;
                facet->plane.n.y *= scale;
                facet->plane.n.z *= scale;
            }

            facet->plane.d = -(facet->vertices[0].z * facet->plane.n.z + facet->vertices[0].y * facet->plane.n.y + facet->vertices[0].x * facet->plane.n.x);
        }
    }

    uint32_t count = facets->facets.Count();

    if (count == first) {
        return 0;
    }

    facets->facetIds.SetCount(count);

    for (uint32_t i = first; i < count; i++) {
        facets->facetIds.m_data[i] = guid.m_guid;
    }

    return count;
}

// VERIFY: a052c929 auto
// OFFSET: 0x0077F330
bool World::GetFacets(CFrustum* frustum, FacetData* facets, uint32_t flags, uint32_t* status) {
    return CMap::QueryFacets(frustum, facets, flags, status);
}

// VERIFY: 8a7aac37 auto
// OFFSET: 0x0077EFE0
int32_t World::FrustumCull(const CAaBox& box) {
    return CWorldScene::FrustumCull(const_cast<CAaBox*>(&box));
}

// VERIFY: aa42c615 auto
// OFFSET: 0x0077F080
int32_t World::QueryMapId() {
    return s_mapId;
}

// VERIFY: a272ba51 auto
// OFFSET: 0x0077F540
int32_t World::ProjectPositionCallback(const C3Vector& position, float& height, void* param) {
    C3Vector end = { position.x, position.y, position.z - 20.0f };
    C3Vector hit = { 0.0f, 0.0f, 0.0f };
    float distance = 1.0f;

    if (!CMap::Intersect(const_cast<C3Vector*>(&position), &end, &hit, &distance, WORLD_QUERY_COLLISION_MASK, nullptr)) {
        return 0;
    }

    height = hit.z;
    return 1;
}

// VERIFY: 7a574776 auto
// OFFSET: 0x0077F0D0
int32_t World::QueryMapObjZoneName(CMapEntity* entity, const char** zoneName) {
    if (!entity) {
        return 0;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->QueryMapObjZoneName(zoneName);
}

// VERIFY: 9105b684 auto
// OFFSET: 0x0077F0F0
int32_t World::QueryMapObjSubzoneName(CMapEntity* entity, const char** subzoneName, int32_t* areaId) {
    if (!entity) {
        return 0;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->QueryMapObjSubzoneName(subzoneName, areaId);
}

// VERIFY: a5a2719e auto
// OFFSET: 0x0077F160
bool World::QueryMapObjIDs(CMapEntity* entity, int32_t* wmoId, int32_t* wmoHash, int32_t* groupNum) {
    if (!entity) {
        return false;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->QueryMapObjIDs(wmoId, wmoHash, groupNum);
}

// VERIFY: 3e1ad2c7 manual
// OFFSET: 0x0077F1B0
bool World::QueryMapObjAreaTable(CMapEntity* entity, WMOAreaTableRec** groupRec, WMOAreaTableRec** rootRec, int32_t* wmoGroupId) {
    if (!entity) {
        return false;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->QueryMapObjAreaTable(groupRec, rootRec, wmoGroupId);
}

// VERIFY: 018bde21 auto
// OFFSET: 0x0077FA00
int32_t World::QueryAreaIdAtPosition(const C3Vector* position, int32_t* areaId) {
    if (CMap::bDungeon) {
        MapRec* mapRec = g_mapDB.GetRecord(s_mapId);
        STORM_ASSERT(mapRec);

        if (mapRec->m_areaTableID) {
            *areaId = mapRec->m_areaTableID;
            return 1;
        }
    }

    C3Vector start(position->x, position->y, position->z + 0.33f);
    C3Vector end(position->x, position->y, position->z - 1760.0f);
    float terrainDistance = 1.0f;
    CMapChunk* chunk = nullptr;
    bool hitTerrain = CMap::VectorIntersectTerrain(&start, &end, &terrainDistance, WORLD_QUERY_TERRAIN | WORLD_QUERY_LIQUID, &chunk);
    float objectDistance = 1.0f;
    bool hitObject = false;
    CMapObjDef* mapObjDef = nullptr;
    CMapObjDefGroup* mapObjDefGroup = nullptr;

    if ((CWorld::enables & Enables::Enable_MapObjs) && CMap::VectorIntersect(&start, &end, WORLD_QUERY_WMO_COLLISION, MAPOBJ_FLAG_NO_HITTEST | MAPOBJ_FLAG_NO_DEPTH_SORT, &objectDistance, nullptr, nullptr, &mapObjDef, &mapObjDefGroup)) {
        hitObject = true;
    }

    if ((!hitTerrain || (hitObject && objectDistance <= terrainDistance)) && hitObject) {
        CMapObjGroup* group = mapObjDef->mapObj->GetGroup(mapObjDefGroup->groupNum, 0);
        WMOAreaTableRec* rec = GetWMOAreaRec(mapObjDef->mapObj->header->wmoID, mapObjDef->nameSet, group->wmoGroupId);

        if (rec && rec->m_areaTableID) {
            *areaId = rec->m_areaTableID;
            return 1;
        }
    }

    *areaId = CMap::QueryAreaIdTerrain(position);
    return 1;
}

// VERIFY: 585e9636 manual
// OFFSET: 0x0077F440
double World::GetFramerate() {
    double total = 0.0;
    int32_t index = profIdx;

    for (int32_t i = 30; i; i--) {
        total += profTimes[index++];

        if (index == 30) {
            index = 0;
        }
    }

    double average = total * 0.033333335;

    if (average >= 0.001) {
        return 1.0 / average;
    }

    return 1000.0;
}

// VERIFY: fa93aad1 auto
// OFFSET: 0x0077F2C0
void World::ObjectSetUpdateCallback(CMapEntity* entity, int32_t (*func)(void*, uint32_t, uint64_t, uintptr_t), void* param) {
    entity->m_func = func;
    entity->funcParam = param;
}

// VERIFY: e0c34576 manual
// OFFSET: 0x00782000
CMapEntity* CMap::ObjectCreateStatic(CM2Model* model, const C44Matrix& matrix, MAP_OBJECT_FUNC func, void* funcParam, uintptr_t param32) {
    STORM_ASSERT(CMap::bActive);

    CMapEntity* entity = CMap::AllocEntity(0);
    entity->AddType(CMapBaseObj::Type_UserCreated);
    entity->staticFlags = (entity->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STATIC_CREATE_CLEAR_MASK) | MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE;
    entity->flags = MAPOBJ_FLAG_UNPLACED;
    entity->m_func = nullptr;
    entity->unused_00B4 = 0;
    C3Vector ambient = CMap::s_mapLight->light.m_ambColor;
    CImVector color;
    color.b = static_cast<uint8_t>(static_cast<int32_t>(ambient.z > 0.0f ? (ambient.z < 1.0f ? ambient.z * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.g = static_cast<uint8_t>(static_cast<int32_t>(ambient.y > 0.0f ? (ambient.y < 1.0f ? ambient.y * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.r = static_cast<uint8_t>(static_cast<int32_t>(ambient.x > 0.0f ? (ambient.x < 1.0f ? ambient.x * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.a = 0xFF;
    entity->targetAmbientColor = color;
    entity->m2AmbientColor = color;
    entity->funcParam32 = param32;
    entity->model = model;
    entity->sphere.c.x = matrix.d0;
    entity->sphere.c.y = matrix.d1;
    entity->diffuseLightScale = 1.0f;
    entity->sphere.c.z = matrix.d2;
    entity->targetDiffuseLightScale = 1.0f;
    entity->sphere.r = 0.0f;
    entity->visCenter = entity->sphere.c;
    ambient = CMap::s_mapLight->light.m_ambColor;
    color.b = static_cast<uint8_t>(static_cast<int32_t>(ambient.z > 0.0f ? (ambient.z < 1.0f ? ambient.z * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.g = static_cast<uint8_t>(static_cast<int32_t>(ambient.y > 0.0f ? (ambient.y < 1.0f ? ambient.y * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.r = static_cast<uint8_t>(static_cast<int32_t>(ambient.x > 0.0f ? (ambient.x < 1.0f ? ambient.x * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.a = 0xFF;
    entity->targetAmbientColor = color;
    entity->m2AmbientColor = color;
    entity->scale = CMath::sqrt_(matrix.a2 * matrix.a2 + matrix.a1 * matrix.a1 + matrix.a0 * matrix.a0);
    entity->position.x = matrix.d0;
    entity->position.y = matrix.d1;
    entity->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE;
    entity->position.z = matrix.d2;
    CMap::LinkStaticEntity(entity);

    if (entity->model) {
        if (!SStrCmpI(s_invisibleStalkerModel, model->m_shared->m_fileNameWithoutPath, STORM_MAX_STR)) {
            entity->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INVISIBLE_STALKER;
        }

        entity->model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
        entity->model->m_lightingArg = entity;
        entity->model->m_refCount++;
    }

    entity->m_func = func;
    entity->funcParam = funcParam;
    return entity;
}

// VERIFY: d82f4501 manual
// OFFSET: 0x00781C90
CMapEntity* CMap::ObjectCreateStaticEx(CM2Model* model, const C44Matrix& matrix, MAP_OBJECT_FUNC func, void* funcParam, uint64_t param64, uintptr_t param32, const char* file, int32_t line) {
    STORM_ASSERT(CMap::bActive);

    CMapEntity* entity = CMap::AllocEntity(0);
    entity->AddType(CMapBaseObj::Type_StaticEntityEx);
    entity->staticFlags = (entity->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STATIC_EX_CREATE_CLEAR_MASK) | MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE;
    entity->m_func = nullptr;
    entity->unused_00B4 = 0;
    entity->flags = MAPOBJ_FLAG_UNPLACED;
    C3Vector ambient = CMap::s_mapLight->light.m_ambColor;
    CImVector color;
    color.b = static_cast<uint8_t>(static_cast<int32_t>(ambient.z > 0.0f ? (ambient.z < 1.0f ? ambient.z * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.g = static_cast<uint8_t>(static_cast<int32_t>(ambient.y > 0.0f ? (ambient.y < 1.0f ? ambient.y * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.r = static_cast<uint8_t>(static_cast<int32_t>(ambient.x > 0.0f ? (ambient.x < 1.0f ? ambient.x * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.a = 0xFF;
    entity->targetAmbientColor = color;
    entity->m2AmbientColor = color;
    entity->flags = MAPOBJ_FLAG_UNPLACED;
    entity->funcParam32 = param32;
    entity->funcParam64 = param64;
    entity->model = model;
    entity->sphere.c.x = matrix.d0;
    entity->sphere.c.y = matrix.d1;
    entity->diffuseLightScale = 1.0f;
    entity->sphere.c.z = matrix.d2;
    entity->targetDiffuseLightScale = 1.0f;
    entity->sphere.r = 0.0f;
    entity->visCenter = entity->sphere.c;
    ambient = CMap::s_mapLight->light.m_ambColor;
    color.b = static_cast<uint8_t>(static_cast<int32_t>(ambient.z > 0.0f ? (ambient.z < 1.0f ? ambient.z * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.g = static_cast<uint8_t>(static_cast<int32_t>(ambient.y > 0.0f ? (ambient.y < 1.0f ? ambient.y * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.r = static_cast<uint8_t>(static_cast<int32_t>(ambient.x > 0.0f ? (ambient.x < 1.0f ? ambient.x * 255.0f + 0.5f : 255.0f) : 0.0f));
    color.a = 0xFF;
    entity->targetAmbientColor = color;
    entity->m2AmbientColor = color;
    entity->scale = CMath::sqrt_(matrix.a2 * matrix.a2 + matrix.a1 * matrix.a1 + matrix.a0 * matrix.a0);
    entity->position.x = matrix.d0;
    entity->position.y = matrix.d1;
    entity->position.z = matrix.d2;
    CMap::LinkStaticEntity(entity);

    if (entity->model) {
        if (!SStrCmpI(s_invisibleStalkerModel, model->m_shared->m_fileNameWithoutPath, STORM_MAX_STR)) {
            entity->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INVISIBLE_STALKER;
        }

        entity->model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
        entity->model->m_lightingArg = entity;
        entity->model->m_refCount++;
    }

    entity->m_func = func;
    entity->funcParam = funcParam;
    return entity;
}

// VERIFY: 146e9bb7 auto
// OFFSET: 0x0077F110
int32_t World::QueryMapObjFileName(CMapEntity* entity, const char** fileName) {
    if (!entity) {
        return 0;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->QueryMapObjFileName(fileName);
}

// VERIFY: 51235d30 auto
// OFFSET: 0x0077F130
bool World::QueryMapObjMinimap(CMapEntity* entity, CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint8_t indoorArea) {
    if (!entity) {
        return false;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->QueryMapObjMinimap(box, quads, maxQuads, inside, indoorArea);
}

// VERIFY: 474c6326 auto
// OFFSET: 0x0077F190
bool World::QueryMapObjMatrix(CMapEntity* entity, C44Matrix* matrix, C44Matrix* invMatrix) {
    if (!entity) {
        return false;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    return entity->QueryMapObjMatrix(matrix, invMatrix);
}

// VERIFY: 1c0aecde manual
// OFFSET: 0x0077F030
void CWorldScene::RenderWeather() {
    World::s_weather->Render();
}

// VERIFY: dc10d6e4 auto
// OFFSET: 0x0077F980
void CWorldScene::RenderBarriers(float elapsedSec) {
    CWorldScene::s_barrier.Render(CWorldScene::s_activeWorldView, elapsedSec);
}

// VERIFY: 8f0548db manual
// OFFSET: 0x00783A60
void World::ObjectSetRenderEnabled(CMapBaseObj* baseObj, BOOL enable) {
    STORM_ASSERT(baseObj);

    if (enable) {
        baseObj->flags = static_cast<MapObjFlag>(baseObj->flags & ~MAPOBJ_FLAG_DISABLED);
    } else {
        baseObj->flags = static_cast<MapObjFlag>(baseObj->flags | MAPOBJ_FLAG_DISABLED);
    }

    if (!(baseObj->GetType() & CMapBaseObj::Type_MapObjDef)) {
        return;
    }

    CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(baseObj);

    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
        CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(link->owner);
        CMapBaseObjLink* next;

        for (CMapBaseObjLink* entityLink = group->entityLinkList.Head(); entityLink; entityLink = next) {
            next = group->entityLinkList.Next(entityLink);
            STORM_ASSERT(entityLink->owner->GetType() & CMapBaseObj::Type_Entity);
            CMapEntity* entity = static_cast<CMapEntity*>(entityLink->owner);
            CMap::FreeBaseObjLink(entityLink);
            CMap::UpdateEntity(entity);
        }
    }
}

// VERIFY: e2777b99 auto
// OFFSET: 0x0077F320
void World::GetFrustumCorners(C3Vector* corners) {
    CWorldScene::GetFrustumCorners(corners);
}

// VERIFY: 66d860e9 manual
// OFFSET: 0x0077F260
int32_t World::QueryGroundType(CMapEntity* entity, int32_t* groundType) {
    if (!entity) {
        return 0;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    if (entity->groundType == -1) {
        return 0;
    }

    *groundType = entity->groundType;
    return 1;
}

// VERIFY: 09260cf1 manual
// OFFSET: 0x00782F20
void World::UpdateObjectFadeouts() {
    uint32_t now = OsGetAsyncTimeMs();

    for (SWModelFadeout* fadeout = s_fadeoutList.Head(); fadeout; ) {
        int32_t elapsed = now - fadeout->m_startTime;
        CM2Model* model = fadeout->m_entity->model;
        SWModelFadeout* next = s_fadeoutList.Next(fadeout);

        if (elapsed <= 2000 && model->CanUpdateNonReadyTextures()) {
            if (fadeout->m_transportGuid) {
                CGObject_C* transport = ClntObjMgrObjectPtr(fadeout->m_transportGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);

                if (transport) {
                    model->SetWorldTransform(fadeout->m_localTransform * transport->GetMatrix());
                } else {
                    fadeout->m_transportGuid = WOWGUID();
                }
            }

            float alpha = (1.0f - static_cast<float>(elapsed) * 0.0005f) * fadeout->m_alpha;

            if (alpha >= 0.0f) {
                model->SetFadeAlpha(alpha <= 1.0f ? alpha * ((3.0f - (alpha + alpha)) * alpha) : 1.0f);
            } else {
                model->SetFadeAlpha(0.0f);
            }
        } else {
            World::ObjectDestroy(fadeout->m_entity);
            fadeout->m_entity = nullptr;
            fadeout->m_link.Unlink();
            s_fadeoutDataPool.LinkToTail(fadeout);
        }

        fadeout = next;
    }
}

// VERIFY: 6429c545 auto
// OFFSET: 0x0077FE00
void World::ObjectSetMoveable(CMapEntity* baseObj, int32_t moveable) {
    STORM_ASSERT(baseObj);

    if (moveable) {
        baseObj->flags = static_cast<MapObjFlag>(baseObj->flags | MAPOBJ_FLAG_PROJ_TEX);
    } else {
        baseObj->flags = static_cast<MapObjFlag>(baseObj->flags & ~MAPOBJ_FLAG_PROJ_TEX);
    }
}

// VERIFY: 380eef33 manual
// OFFSET: 0x007823D0
static int32_t ObjectFadeoutCallback(void* param, uint32_t flags, uint64_t param64, uintptr_t param32) {
    CMapEntity* entity = static_cast<CMapEntity*>(param);

    if (!entity) {
        return 0;
    }

    if (flags & MAP_OBJECT_FUNC_VISIBLE) {
        entity->model->SetAnimating(1);
        CM2Model* model = entity->model;

        if (model->m_attachParent) {
            model->m_runtimeFlags |= M2_FLAGS::M2_ATTACHED_DRAW_ENABLED;
        } else {
            model->m_runtimeFlags |= M2_FLAGS::M2_DRAW_ENABLED;
        }

        if (model->m_attachParent) {
            model->m_runtimeFlags |= M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED;
        } else {
            model->m_runtimeFlags |= M2_FLAGS::M2_PARTICLES_ENABLED;
        }

        return 1;
    }

    CM2Model* model = entity->model;

    if (model->m_attachParent) {
        model->m_runtimeFlags &= ~M2_FLAGS::M2_ATTACHED_DRAW_ENABLED;
    } else {
        model->m_runtimeFlags &= ~M2_FLAGS::M2_DRAW_ENABLED;
    }

    if (model->m_attachParent) {
        model->m_runtimeFlags &= ~M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED;
    } else {
        model->m_runtimeFlags &= ~M2_FLAGS::M2_PARTICLES_ENABLED;
    }

    entity->model->SetAnimating(0);
    model = entity->model;

    if (model->m_attachParent) {
        model->m_runtimeFlags &= ~M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED;
    } else {
        model->m_runtimeFlags &= ~M2_FLAGS::M2_PARTICLES_ENABLED;
    }

    return 1;
}

// VERIFY: b75aa230 manual
// OFFSET: 0x00783630
void CGObject_C::PrepareToFadeInt(CMapEntity* entity, float alpha, uint64_t transportGuid) {
    if (!entity) {
        return;
    }

    if (!entity->model || !entity->model->IsDrawable(0, 0) || alpha < 0.01f || (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN)) {
        World::ObjectDestroy(entity);
        return;
    }

    SWModelFadeout* fadeout = s_fadeoutDataPool.Head();

    if (!fadeout) {
        fadeout = s_fadeoutDataPool.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
    }

    fadeout->m_entity = entity;
    fadeout->m_startTime = OsGetAsyncTimeMs();
    fadeout->m_alpha = alpha;

    if (transportGuid) {
        CGObject_C* transport = ClntObjMgrObjectPtr(WOWGUID{ transportGuid }, TYPE_GAMEOBJECT, __FILE__, __LINE__);

        if (transport) {
            fadeout->m_transportGuid.m_guid = transportGuid;
            C44Matrix world = entity->model->m_worldTransform;
            fadeout->m_localTransform = world * transport->GetMatrix().AffineInverse();
        } else {
            fadeout->m_transportGuid = WOWGUID();
        }
    } else {
        fadeout->m_transportGuid = WOWGUID();
    }

    s_fadeoutList.LinkToTail(fadeout);
    entity->m_func = ObjectFadeoutCallback;
    entity->funcParam = entity;
}

// VERIFY: 9ca78c2b auto
// OFFSET: 0x0077F040
void World::NewFootprint(int32_t textureId, const float* size, const C3Vector* position, float facing, int32_t left, int32_t terrainType, int32_t activePlayer) {
    CMap::NewFootprint(textureId, size, position, facing, left, terrainType, activePlayer);
}

// VERIFY: 04260407 manual
// OFFSET: 0x0077FBF0
int32_t World::QueryOutdoors(CMapEntity* entity) {
    if (!entity) {
        return 1;
    }

    STORM_ASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
    CMapObjDef* mapObjDef;
    CMapObj* mapObj;
    CMapObjDefGroup* mapObjDefGroup;
    CMapObjGroup* mapObjGroup = nullptr;

    if (entity->GetMapObjAndGroup(mapObjDef, mapObj, mapObjDefGroup, mapObjGroup, 0)) {
        int32_t outdoors = (mapObjGroup->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) != 0;
        WMOAreaTableRec* rec = GetWMOAreaRec(mapObj->header->wmoID, mapObjDef->nameSet, mapObjGroup->wmoGroupId);

        if (!rec) {
            return outdoors;
        }

        if (rec->m_Flags & WMO_AREA_FLAG_FORCE_OUTDOORS) {
            return 1;
        }

        return (rec->m_Flags & WMO_AREA_FLAG_FORCE_INDOORS) ? 0 : outdoors;
    }

    int32_t areaId = CMap::QueryAreaIdTerrain(&entity->position);
    AreaTableRec* area = g_areaTableDB.GetRecord(areaId);

    if (!area || (area->m_flags & AREA_FLAG_FORCE_OUTDOORS)) {
        return 1;
    }

    return (area->m_flags & AREA_FLAG_FORCE_INDOORS) ? 0 : 1;
}

// VERIFY: 4fb148c8 auto
// OFFSET: 0x00783500
CMapBaseObj* CWorld::ObjectCreate(const char* name, const C3Vector& position, float facing, BOOL waitLoad, int32_t snap, uint64_t guid, uint32_t doodadSetCount, const int16_t* doodadSets, float* radius, uint32_t id) {
    STORM_ASSERT(CMap::bActive);

    const char* extension = SStrChrR(name, '.');

    if (extension && !SStrCmpI(extension, ".wmo", STORM_MAX_STR)) {
        CMapObjDef* mapObjDef = CMap::CreateMapObjDef(name, &position, facing, waitLoad, doodadSetCount, doodadSets, radius, id);
        STORM_ASSERT(mapObjDef);
        mapObjDef->objectGuid.m_guid = guid;
        CMapBaseObjLink* link = CMap::AllocBaseObjLink(mapObjDef);
        link->ref = nullptr;
        CMap::mapObjDefLinkList.LinkToTail(link);

        if (snap) {
            CMap::SnapBaseObjToSubChunk(mapObjDef, &position, facing);
            CMapObjDef::UpdatePos(mapObjDef, &position, facing, 0.0f, 0.0f);
        }

        mapObjDef->AddRef();

        return mapObjDef;
    }

    CMapDoodadDef* doodadDef = CMap::CreateDoodadDef(name, &position, facing, waitLoad);
    STORM_ASSERT(doodadDef);
    doodadDef->staticFlags |= (MAP_STATIC_FLAGS::MAP_STATIC_FLAG_EXTERNAL | MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LINK_MULTIPLE_WMO_GROUPS);
    doodadDef->collisionGuid.m_guid = guid;

    if (snap) {
        CMap::SnapBaseObjToSubChunk(doodadDef, &position, facing);
        CMap::UpdateDoodadDef(doodadDef, &position, facing);
    }

    doodadDef->AddRef();

    return doodadDef;
}

// VERIFY: 1612d04a auto
// OFFSET: 0x0077FF10
void World::ObjectSetSequenceFinishedCallback(CMapEntity* baseObj, void (*callback)(CM2Model* model, uint32_t boneId, uint32_t sequenceId, int32_t interrupted, uint32_t time, uint64_t param), uint64_t param, uint16_t specialDoodadSet) {
    STORM_ASSERT(baseObj);

    if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
        static_cast<CMapObjDef*>(static_cast<CMapBaseObj*>(baseObj))->SetSequenceFinishedCallback(callback, param, specialDoodadSet);
    } else if (baseObj->GetType() & CMapBaseObj::Type_DoodadDef) {
        STORM_ASSERT(specialDoodadSet==0);

        if (baseObj->model) {
            baseObj->model->SetSequenceCallback(callback, param);
        }
    }
}

// VERIFY: f7bce300 auto
// OFFSET: 0x0077FD60
void World::ObjectUpdate(CMapBaseObj* object, const C3Vector* position, float facing, float pitch, float roll, BOOL snap) {
    if (snap) {
        CMap::SnapBaseObjToSubChunk(object, position, facing);
    }

    if (object->GetType() & CMapBaseObj::Type_MapObjDef) {
        CMapObjDef::UpdatePos(static_cast<CMapObjDef*>(object), position, facing, pitch, roll);
    } else if (object->GetType() & CMapBaseObj::Type_DoodadDef) {
        CMap::UpdateDoodadDef(static_cast<CMapDoodadDef*>(object), position, facing);
    }
}

// VERIFY: b0e04ce8 auto
// OFFSET: 0x0077FDD0
void World::ObjectUpdate(CMapEntity* entity, const C44Matrix& matrix) {
    CMapBaseObj* object = entity;

    if (object->GetType() & CMapBaseObj::Type_MapObjDef) {
        CMapObjDef::UpdateMatrix(reinterpret_cast<CMapObjDef*>(object), matrix);
    } else if (object->GetType() & CMapBaseObj::Type_DoodadDef) {
        CMap::UpdateDoodadDefTransform(reinterpret_cast<CMapDoodadDef*>(object), matrix);
    }
}

// VERIFY: 5db11fb5 auto
// OFFSET: 0x0077F8F0
void World::SetFrameCntCallback(void (*callback)()) {
    s_FrameCntCallback = callback;
}

// VERIFY: 0bce3425 manual
// OFFSET: 0x0077FFB0
bool World::ObjectTestConvexVolume(CMapEntity* baseObj, const C3Vector& point) {
    STORM_ASSERT(baseObj);

    uint16_t type = baseObj->GetType();

    if (type & CMapBaseObj::Type_MapObjDef) {
        STORM_ASSERT(static_cast<CMapObjDef*>(static_cast<CMapBaseObj*>(baseObj))->mapObj); // 12213: "((CMapObjDef*)baseObj)->mapObj"
        return static_cast<CMapObjDef*>(static_cast<CMapBaseObj*>(baseObj))->mapObj->TestConvexVolume(point);
    }

    if (!(type & CMapBaseObj::Type_DoodadDef)) {
        return true;
    }

    CM2Model* model = static_cast<CMapStaticEntity*>(static_cast<CMapBaseObj*>(baseObj))->model;

    if (!model || !model->IsLoaded(0, 0)) {
        return false;
    }

    model = static_cast<CMapStaticEntity*>(static_cast<CMapBaseObj*>(baseObj))->model;

    if (!(model->m_shared->m_flags & CM2Shared::SHARED_FLAGS::FLAG_MODEL_LOADED)) {
        model->WaitForLoad(nullptr);
    }

    CAaBox bounds = model->m_shared->m_data->collisionBounds.m_extent;
    C4Plane planes[6];
    planes[0].n = C3Vector(1.0f, 0.0f, 0.0f);
    planes[0].d = -bounds.t.x;
    planes[1].n = C3Vector(0.0f, 1.0f, 0.0f);
    planes[1].d = -bounds.t.y;
    planes[2].n = C3Vector(0.0f, 0.0f, 1.0f);
    planes[2].d = -bounds.t.z - 1.6404123f - 0.013888889f;
    planes[3].n = C3Vector(-1.0f, 0.0f, 0.0f);
    planes[3].d = bounds.b.x;
    planes[4].n = C3Vector(0.0f, -1.0f, 0.0f);
    planes[4].d = bounds.b.y;
    planes[5].n = C3Vector(0.0f, 0.0f, -1.0f);
    planes[5].d = bounds.b.z;

    for (uint32_t i = 0; i < 6; i++) {
        if (planes[i].n.x * point.x + planes[i].n.z * point.z + planes[i].n.y * point.y + planes[i].d > 0.0f) {
            return false;
        }
    }

    return true;
}

// STATIC: 0x00ADF7F0
int32_t CWorld::s_waterRipples = 1;

// VERIFY: ae98adec auto
// OFFSET: 0x0077F690
int32_t CWorld::ConsoleCommand_WaterRipples(const char* command, const char* arguments) {
    sscanf(arguments, "%d", &CWorld::s_waterRipples);
    return 1;
}

// VERIFY: 05445309 auto
// OFFSET: 0x0077F6B0
int32_t CWorld::ConsoleCommand_WaterParticulates(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Particulates) {
        ConsoleWrite("Particulates disabled", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_Particulates;
    } else {
        ConsoleWrite("Particulates enabled", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_Particulates;
    }

    return 1;
}

// VERIFY: 6b7e55e5 auto
// OFFSET: 0x0077F650
int32_t CWorld::ConsoleCommand_ShowCull(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Culling) {
        ConsoleWrite("Terrain culling disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_Culling;
    } else {
        ConsoleWrite("Terrain culling enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_Culling;
    }

    return 1;
}

// VERIFY: 70dab189 auto
// OFFSET: 0x0077F7E0
int32_t CWorld::ConsoleCommand_ShowShadow(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Shadow) {
        ConsoleWrite("Terrain shadow disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_Shadow;
    } else {
        ConsoleWrite("Terrain shadow enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_Shadow;
    }

    return 1;
}

// VERIFY: c47cd1e6 auto
// OFFSET: 0x0077F870
// A switch with no effect: nothing reads CWorld::bShowSimpleDoodads in 0.5.3, 0.9.1 or 3.3.5 (only CWorld::Initialize
// and this command write it). 4.1 has neither the flag nor the command.
int32_t CWorld::ConsoleCommand_ShowSimpleDoodads(const char* command, const char* arguments) {
    if (CWorld::bShowSimpleDoodads) {
        ConsoleWrite("Simple doodads disabled.", DEFAULT_COLOR);
        CWorld::bShowSimpleDoodads = 0;
        return 1;
    }

    ConsoleWrite("Simple doodads enabled.", DEFAULT_COLOR);
    int32_t result = 1;
    CWorld::bShowSimpleDoodads = result;
    return result;
}

// VERIFY: e24c8564 auto
// OFFSET: 0x0077F5B0
int32_t CWorld::ConsoleCommand_ShowDetailDoodads(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_DetailDoodads) {
        ConsoleWrite("Detail doodads disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_DetailDoodads;
    } else {
        ConsoleWrite("Detail doodads enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_DetailDoodads;
    }

    return 1;
}

// VERIFY: b924ea7d auto
// OFFSET: 0x0077F820
int32_t CWorld::ConsoleCommand_ShowLowDetail(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_LowDetail) {
        ConsoleWrite("Terrain low detail disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_LowDetail;
    } else {
        ConsoleWrite("Terrain low detail enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_LowDetail;
    }

    return 1;
}

// VERIFY: cdeaae87 auto
// OFFSET: 0x0077F600
int32_t CWorld::ConsoleCommand_MaxLOD(const char* command, const char* arguments) {
    uint32_t lod;
    sscanf(arguments, "%d", &lod);

    if (lod > 3) {
        World::lodMax = 3;
        return 1;
    }

    if (lod < 2) {
        lod = 2;
    }

    World::lodMax = lod;
    return 1;
}

// VERIFY: c74f284a manual
// OFFSET: 0x0077F700
int32_t CWorld::ConsoleCommand_DetailDoodadAlpha(const char* command, const char* arguments) {
    uint32_t alphaRef;
    sscanf(arguments, "%d", &alphaRef);

    if (alphaRef <= 0xFF) {
        CWorld::detailDoodadAlphaRef = alphaRef;
    } else {
        ConsoleWrite("Alpha ref range 0 - 255.", DEFAULT_COLOR);
    }

    return 1;
}

// VERIFY: 54e3d8ec auto
// OFFSET: 0x0077F750
int32_t CWorld::ConsoleCommand_CharacterAmbient(const char* command, const char* arguments) {
    float ambient;
    sscanf(arguments, "%f", &ambient);

    if (ambient < 0.0f || ambient > 1.0f) {
        ConsoleWrite("Ambient multiply range 0.0 - 1.0.", DEFAULT_COLOR);
        return 1;
    }

    CMapStaticEntity::s_characterAmbient = ambient + ambient + 1.0f;
    s_disableAreaAmbient = ambient > 0.0f;
    return 1;
}

// VERIFY: ed3a1d1c manual
// OFFSET: 0x00780E20
int32_t CWorld::ConsoleCommand_SetShadow(const char* command, const char* arguments) {
    float color[4];
    sscanf(arguments, "%f %f %f %f", &color[0], &color[1], &color[2], &color[3]);

    for (uint32_t i = 0; i < 4; i++) {
        if (color[i] < 0.0f || color[i] > 1.0f) {
            ConsoleWrite("Color values must be in range (0.0,1.0).", DEFAULT_COLOR);
            return 0;
        }
    }

    CImVector argb;
    argb.b = static_cast<uint8_t>(color[3] * 255.0f);
    argb.g = static_cast<uint8_t>(color[2] * 255.0f);
    argb.r = static_cast<uint8_t>(color[1] * 255.0f);
    argb.a = static_cast<uint8_t>(static_cast<int32_t>(255.0f * color[0]));
    CWorld::SetShadowColor(argb);
    return 1;
}
