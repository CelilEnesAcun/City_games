using UnrealBuildTool;

public class CityGamesTarget : TargetRules
{
    public CityGamesTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("CityGames");
    }
}
