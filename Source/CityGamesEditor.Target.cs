using UnrealBuildTool;

public class CityGamesEditorTarget : TargetRules
{
    public CityGamesEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("CityGames");
    }
}
