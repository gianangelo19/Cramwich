// Native animation for every Cramwich character: plays the Blender clips (Idle/Run loop, Attack/Hit/Death one-shots)
// with crossfades, and raises Toast's stack bones (lid_lift, face_lift) by the filling stack height at runtime,
// so no Animation Blueprint asset is needed.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CramwichAnimInstance.generated.h"

class UAnimSequence;

UENUM()
enum class ECramwichClip : uint8
{
	Idle,
	Run,
	Attack,
	Hit,
	Death,
	MAX
};

struct FCramwichClipState
{
	UAnimSequence* Seq = nullptr;
	float Time = 0.f;
	float Rate = 1.f;
	bool bLoop = true;
};

USTRUCT()
struct FCramwichAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FCramwichAnimProxy() {}
	FCramwichAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	FCramwichClipState Cur;
	FCramwichClipState Prev;
	float Blend = 1.f;
	float StackHeight = 0.f;
	float PropScale = 1.f;
};

UCLASS(Transient, NotBlueprintable)
class CRAMWICHGAME_API UCramwichAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Load Idle/Run/Attack/Hit/Death from /Game/Cramwich/Characters/<Name>/A_<Name>_<Clip>. */
	void SetupClips(const FString& CharacterName);

	/** Base locomotion: speed in cm/s picks Idle or Run and scales the run cycle. */
	void SetLocomotion(float Speed, float RunReferenceSpeed);

	/** Play a one-shot over locomotion; Death holds its last frame. */
	void PlayOneShot(ECramwichClip Clip, float Rate = 1.f);
	bool IsPlayingOneShot() const { return bOneShot; }
	bool IsDead() const { return CurClip == ECramwichClip::Death; }
	float GetClipLength(ECramwichClip Clip) const;

	float StackHeight = 0.f;
	float PropScale = 1.f;   // scales the "prop" bone (the toothpick in the hand); Toast hides it mid-slash
	float BlendTime = 0.12f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FCramwichAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
	friend struct FCramwichAnimProxy;
	void SwitchTo(ECramwichClip Clip, float Rate, bool bLoop);

	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Clips;

	FCramwichClipState Cur;
	FCramwichClipState Prev;
	ECramwichClip CurClip = ECramwichClip::MAX;
	float Blend = 1.f;
	bool bOneShot = false;
	float Speed = 0.f;
	float RunRef = 600.f;
};
