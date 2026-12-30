using UnrealBuildTool;
public class Rushyard : ModuleRules {
 public Rushyard(ReadOnlyTargetRules target) : base(target) {
  PCHUsage=PCHUsageMode.UseExplicitOrSharedPCHs;
  if (Target.Platform == UnrealTargetPlatform.Linux) AddEngineThirdPartyPrivateStaticDependencies(Target,"SDL3");
  PublicDependencyModuleNames.AddRange(new[]{ "Core","CoreUObject","Engine","AudioMixer","Sockets","ApplicationCore","InputCore","Slate","SlateCore","ProceduralMeshComponent" });
 }
}
