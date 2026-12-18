#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "PaperZDCharacter.h"
#include "Interfaces/Fight_Interface.h"
#include "Abilities/GameplayAbility.h"
#include "Fight/Components/StateComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/SpringArmComponent.h"
#include "Interfaces/Interact_Interface.h"

class UBasePlayerStatusWidget;

#include "BasePXCharacter.generated.h"

class ABaseInteractableItem;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerDie);

// 发起攻击的监听事件
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerAttackStart, EAttackType, AttackType, FVector, AttackDirection);

class ABaseWeapon;
class ABasePlatform;

class UInputAction;
class UAbilityComponent;
class UBuffComponent;
class UTalentComponent;

class UPXASComponent;
class UStateComponent;
class UFightComponent;

class UCameraComponent;
class USpringArmComponent;
class UActorInteractorComponentOverlap;

struct FInputActionValue;


USTRUCT(BlueprintType)
struct FEffectGameplayTags
{
	GENERATED_BODY()
private:
	TMap<FGameplayTag, float> Data;

public:
	bool Contains(const FGameplayTag& Tag) const
	{
		return Data.Contains(Tag);
	}

	float GetData(const FGameplayTag& Tag) const
	{
		if ( Data.Contains(Tag))
		{
			return Data[Tag];
		}
		return 0.0f;
	}
	
	float operator[](const FGameplayTag& Tag) const {
		if ( Data.Contains(Tag))
		{
			return Data[Tag];
		}
		return 0.0f;
	}

	void SetData(const FGameplayTag& Tag, float Value)
	{
		Data.Add(Tag, Value);
	}

	void AddData(const FGameplayTag& Tag, float Value)
	{
		if (Data.Contains(Tag))
		{
			Data[Tag] += Value;
		}
		else
		{
			Data.Add(Tag, Value);
		}
	}

	TArray<FGameplayTag> GetAllKeys() const
	{
		TArray<FGameplayTag> Keys;
		Data.GenerateKeyArray(Keys);
		return Keys;
	}
};



UCLASS(BlueprintType, Blueprintable)
class PIXELBLITZ_API ABasePXCharacter : public APaperZDCharacter, public IFight_Interface, public IInteract_Interface,
										public IAbilitySystemInterface
{
	GENERATED_BODY()

	UFUNCTION(BlueprintCallable)
	void LoadData();
	
	float FallingStartTime;
	bool PreFrameFalling = false;
	bool PreSpriteLeft = false;
	FVector CameraOffsetForBulletTime;
	float JumpStartTime = -1;
	TWeakObjectPtr<ABasePlatform> JumpTakeoffPlatform;

	ABasePlatform* ResolvePlatformActor(const FHitResult* Hit = nullptr) const;

	UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = true))
	UBasePlayerStatusWidget* PlayerStatusWidget;
	
public:

	// 要在蓝图类中直接设定
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	class UPXCharacterDataAsset* DataAsset;
	
	UPROPERTY(BlueprintAssignable)
	FOnPlayerDie OnPlayerDie;

	UPROPERTY(BlueprintAssignable, BlueprintCallable)
	FOnPlayerAttackStart OnPlayerAttackStart;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector VelocityRepelFactor = FVector(1.0, 1.0, 1.2);

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float DashInitSpeedPercent = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float DashNewDirSpeedPercent = 0.2;
	
	int AttackHitComboNum = 0;

	float ScaleLerpValue = 0;
	float ScaleCurValue = 1.0f;
	FVector InitScale;


	UFUNCTION(BlueprintCallable, BlueprintPure)
	FVector GetSpriteForwardVector();

	
#pragma region 临时存储数据，后续看存到哪

	UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = true))
	int PerfectDodgeTimes = 0;

	UPROPERTY(BlueprintReadWrite, Category = Achievement)
	bool HasOneHealthPoint = false;

	UPROPERTY(BlueprintReadWrite, Category = Achievement)
	int AirDashTimes = 0;
	
#pragma endregion 

	
	virtual void Tick_SaveFallingStartTime(float DeltaSeconds);
	virtual void Tick_SpriteRotation(float DeltaSeconds); // 漂移式偏转
	virtual void Tick_SpringArmMotivation(float DeltaSeconds);

	UPROPERTY(BlueprintReadOnly, EditAnywhere)
	float MinDot_VelocityToCamera = 0.1f;
	UPROPERTY(BlueprintReadOnly, EditAnywhere)
	float MinCP_VelocityToCamera = 0.1f;

	bool TurnLeft;
	bool TurnRight;
	
	FVector CurCameraOffset;
	TMap<FName, FVector> CameraOffsetMap;
	UFUNCTION(BlueprintCallable)
	void AddCameraOffset(FName OffsetName, FVector Offset, float SustainTime = 0);
	
	UFUNCTION(BlueprintCallable)
	void RemoveCameraOffset(FName OffsetName);

#pragma region 对话镜头
	// 对话进行时把镜头锚点移向玩家与 NPC 之间，并拉近视距
	// 由 APXPlayerState 在对话 UI 创建/销毁时驱动（SetDialogueCameraFocus / ClearDialogueCameraFocus）

	TWeakObjectPtr<AActor> DialogueCameraTargetActor;

	/** 镜头锚点在 玩家→NPC 连线上的位置比例：0=玩家位置，1=NPC 位置 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Dialogue")
	float DialogueCameraFocusFactor = 0.6f;

	/** 对话时的视距缩放系数（乘在 CurSpringArmLength 上，1=不缩放） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Dialogue")
	float DialogueSpringArmLengthFactor = 0.55f;

	/** 当前实际生效的视距系数，逐帧向目标值平滑 */
	float CurDialogueSpringArmFactor = 1.f;

	UFUNCTION(BlueprintCallable, Category = "Camera|Dialogue")
	void SetDialogueCameraFocus(AActor* TargetNPC);

	UFUNCTION(BlueprintCallable, Category = "Camera|Dialogue")
	void ClearDialogueCameraFocus();
#pragma endregion
	
	void SetLanding(const bool V, const float time = 0.1f);

	// 金币替身（Ability.GoldSubstitute）：致命伤时消耗金币抵缺口保 1 HP；每条命一次
	bool bGoldSubstituteUsedThisLife = false;

	// HUD 随身钱包刷新公开入口（RefreshGoldNum 保数据 + OnPickGold BP 表现事件，与 OnPickGold_Implementation
	// 的表现层一致但不派发 PickGold Timing——花费语义≠拾取语义）。PlayerStatusWidget 是 private，
	// 类外（如金币替身防御技能）统一走此方法，不得直调 Widget。
	void RefreshWalletHUD();

	// HUD 生命（心）刷新公开入口：与 RefreshWalletHUD 对称——PlayerStatusWidget 是 private，
	// 类外（如商人购买补命）不能直调 Widget，统一走此方法，内部派发可被 BP 覆写的 RefreshLife。
	void RefreshLifeHUD();

	void OnHPChanged(int32 OldValue, int32 NewValue);
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	void CheckNearDeath();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	void Revive();

#pragma region GAS


	UPROPERTY(BlueprintReadOnly)
	UPXASComponent* CachedASC;

	// 自带 ASC：不依赖 PlayerState 的角色（对话切换 / NPC 展示）用它做属性容器，
	// 否则这类角色 GetAbilitySystemComponent() 返回空，LoadData 与蓝图全部失效
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GAS")
	TObjectPtr<UPXASComponent> OwnedASC;

	UPROPERTY()
	TObjectPtr<class UPXAttributeSet> OwnedAttributeSet;
		
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UPROPERTY()
	TWeakObjectPtr<class UPXAttributeSet> AttributeSetBase;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<TSubclassOf<UGameplayEffect>> InitEffects;

#pragma endregion
	
	ABasePXCharacter(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = GAS)
	UPXAttributeSet* GetAttributeSet() const;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UStateComponent* StateComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UFightComponent* FightComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UAbilityComponent* AbilityComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UBuffComponent* BuffComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	USpringArmComponent* SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UCameraComponent* Camera;
	
	float PreSpringArmZ = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = View)
	FVector FrontViewFactor = {0.4, 0.4, 0.1};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = View)
	FVector FollowViewFactor = {-0.2, -0.5, -0.1};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = View)
	FVector SpringArmMotivationVelocityPowFactor = {1.0f, 1.0f, 1.0f};
	
	
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ASC 依赖 PlayerState，Possess / PlayerState 复制到达后需要通知 StateComponent 重新解析
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = GameplayFlow)
	void ToStartPoint();

	
	UFUNCTION(BlueprintCallable, BlueprintPure, BlueprintNativeEvent, Category = Movement)
	bool SelfCanJump();
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = Movement)
	void JumpStart();
	virtual void Jump() override;
	virtual void OnJumped_Implementation() override;
	virtual void Falling() override;
	virtual void Landed(const FHitResult& Hit) override;
	
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void ReadyToStart();

	UPROPERTY(BlueprintReadOnly)
	ABaseWeapon* Weapon;
	
	UFUNCTION(BlueprintCallable)
	void LoadWeapon(TSubclassOf<ABaseWeapon> WeaponClass = nullptr);

	
	UPROPERTY(BlueprintReadOnly, Category = View)
	float CurBlendPitch = -20.0f;

	UPROPERTY(BlueprintReadOnly, Category = View)
	float CurDot_VelocityToCamera = 0;
	
	
	// 玩家视角水平转移角度
	UPROPERTY(BlueprintReadWrite, Category = View)
	float DeltaBlendYaw = 0.0f;
	// 玩家视角水平转移
	UPROPERTY(BlueprintReadOnly, Category = View)
	float CurBlendYaw = 0.0f;

	// 实际上就是Sight
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = View)
	float BasicSpringArmLength = 280.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = View)
	float CurSpringArmLength = 280.0f;

	// Right就是东侧
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = View)
	FVector GetRightVectorWithBlendYaw();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = View)
	FVector GetVectorFaceToCamera();
	

	UPROPERTY(BlueprintReadWrite, Category = Movement)
	int CurJumpCount = 0;
	UPROPERTY(BlueprintReadWrite, Category = Movement)
	int32 MaxJumpCount = 2;
	
	UPROPERTY(BlueprintReadOnly, Category = Movement)
	bool bDead;
	
	UPROPERTY(BlueprintReadOnly, Category = Movement)
	bool bHurt;

	// 处于击退的硬直状态
	UPROPERTY(BlueprintReadOnly, Category = Movement)
	bool bRepulsion;

	// 强击退覆盖动画代次：连续受击时旧硬直定时器不得掐断新一次击退动画
	int32 KnockbackOverrideSerial = 0;

	// 强击退倒飞朝向写权：击退动画是固定"向左倒飞"姿势，硬直期间接管 Sprite 旋转，
	// 使倒飞方向与击退方向一致（漂移逻辑按"面朝速度方向"翻转，与倒飞方向恰好相反）。
	bool bKnockbackFacingLock = false;
	float KnockbackFacingYaw = 0.f;

	// 实际击退力方向（世界空间水平，= 玩家位置-怪物位置），由 StateComponent::KnockBack 写入。
	// PowerRepulsion 接口只传力度，方向走此缓存；用它而非 Velocity（硬直期会被物理改写）。
	FVector KnockbackForceDir2D = FVector::ZeroVector;
	void SetKnockbackForceDir(const FVector& InDir) { KnockbackForceDir2D = InDir.GetSafeNormal2D(); }
	
	UPROPERTY(BlueprintReadOnly, Category = Movement)
	bool bJumping;
	
	UPROPERTY(BlueprintReadOnly, Category = Movement)
	bool bFalling;

	UPROPERTY(BlueprintReadOnly, Category = Movement)
	bool bLanding;

	// 处于攻击前摇
	UPROPERTY(BlueprintReadWrite, Category = Animation)
	bool bAttackStartup;
	
	// 用于管理攻击效果生效，暂不用于动画控制
	UPROPERTY(BlueprintReadWrite, Category = Animation)
	bool bInAttackEffect;
	
	UPROPERTY(BlueprintReadWrite, Category = Animation)
	bool bInAttackSkill;

	// 蓄力技能进行中（旋风斩 / 强化剑锋闪）：OnSkillEffectEnd 时与 bInAttackSkill 一起触发 AttackSkillEnd 时机（天赋 GA 消耗用）
	// 独立于 bInAttackSkill，避免普攻转技能与蓄力技能时间线交叠时误消费；CancelAttackHold 打断时会清掉
	bool bInHoldingSkill = false;
	
	// 冲刺进入
	UPROPERTY(BlueprintReadOnly, Category = Animation)
	bool bDashing;

	// 冲刺生效期间
	UPROPERTY(BlueprintReadWrite, Category = Animation)
	bool InSkillEffect;

	// 攻击蓄力中
	UPROPERTY(BlueprintReadOnly, Category = Animation)
	bool bAttackHolding;

	// 蓄力攻击释放
	UPROPERTY(BlueprintReadOnly, Category = Animation)
	bool bAttackFire;

#pragma region 瞄准写权（漂移偏转 / BlendYaw / 瞄准 三者争抢 Sprite 旋转的仲裁）
	// 瞄准方（蓄力箭蓝图）置 true 后接管 Sprite 旋转：漂移偏转暂停、BlendYaw 增量暂存
	UPROPERTY(BlueprintReadOnly, Category = "Attack|Aim")
	bool bAimOverride = false;

	// 瞄准期间 Sprite 应取的世界朝向 Yaw，由瞄准方每帧更新（通常 = 指向锁定目标）
	UPROPERTY(BlueprintReadWrite, Category = "Attack|Aim")
	float AimOverrideYaw = 0.f;

	// 瞄准期间被暂存的视角横移增量，松弓后归还给 CurBlendYaw
	float PendingBlendYaw = 0.f;

	// 松弓后 Sprite 从瞄准朝向滑回漂移朝向的残差
	float AimRemainYaw = 0.f;

	// 最近一次漂移偏转实际断言的基准朝向（静止松弓滑回时作终点）
	float LastSpriteBaseYaw = 0.f;

	// 漂移偏转目标朝向计算（Tick 与松弓残差共用同一套判定，保证滑回终点=漂移本应断言的朝向）
	float CalcDriftTargetYaw(bool& bOutAsserted);

	// 松弓后视角增量归还 / 朝向残差滑回的时间常数（指数平滑）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack|Aim", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float AimReleaseBlendTime = 0.15f;

	UFUNCTION(BlueprintCallable, Category = "Attack|Aim")
	void SetAimOverride(bool V);
#pragma endregion

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Holding", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float AttackHoldMoveSpeedSub = 50.0f;

#pragma region 近战蓄力（Melee AttackHold：蓄力剑锋闪 / 旋风斩）
	// 累积从按下起算（含普攻动画期）；入场 = 超过 DataAsset->AttackHoldStartTime 且普攻已结算且仍按住
	// 表现（VFX/震动）与技能实现（旋风斩/强化剑锋闪）都在 BP 插拔面，通过下方 BP_ 钩子接入

	// 输入层按下标志：NormalAttack 绑定在 Triggered（持续触发），用它区分"本按首帧"与"按住重复触发"
	bool bAttackInputDown = false;

	// 本按的蓄力累积窗口是否开启（成功发起普攻后开启，松开/打断后关闭）
	bool bAttackHoldAccumulating = false;

	// 蓄力累积时长（秒），从按下起算
	float AttackHoldElapsed = 0.f;

	// 蓄力循环计时器步长
	static constexpr float AttackHoldTickRate = 0.02f;

	// 已满蓄
	bool bAttackFullyCharged = false;

	// 释放瞬间锁存的蓄力强度 [0,1]（本次释放动作内有效；<0 = 无蓄力，伤害/速度等倍率均为原值）
	float ChargeStrengthLatch = -1.f;

	// 近战蓄力是否开启（Melee + DataAsset 开关）
	bool IsMeleeChargeEnabled() const;

	// 按下成功发起普攻后开启累积窗口
	void StartAttackHoldAccumulate();

	// 循环计时器回调：入场判定（守卫：仍按住 + 普攻已结算）与满蓄判定
	void TickAttackHold();

	// 统一打断/取消：bConsume=false 打断语义（清蓄力态 + 清伤害/冲刺倍率锁存）；bConsume=true 表示蓄力已被本次释放消耗
	UFUNCTION(BlueprintCallable, Category = "Attack|MeleeHold")
	void CancelAttackHold(bool bConsume = false);

	// 松开时的近战释放结算：已入场 → 旋风斩（地面/空中直接释放）；未入场 → 静默取消
	void ResolveChargeRelease();

	// 满蓄瞬间（震动在 C++，爆闪/色相在 BP）
	void OnAttackFullyCharged();

	// 蓄力强度：[0,1]，入场（0.8s）= 0 → 满蓄（1.5s）= 1；未进入蓄力态返回 0
	// 这是表现强度与伤害乘区共用的唯一进度源，伤害倍率 = Lerp(Min, Max, 强度)，由 GetAttackDamage 统一结算
	UFUNCTION(BlueprintPure, Category = "Attack|MeleeHold")
	float GetAttackChargeScale() const;

	// 本次攻击生效的蓄力强度：取释放瞬间锁存值；返回 <0 表示本次攻击没有蓄力加成
	float GetChargeStrengthForAttack() const;

	// 蓄力伤害倍率：无蓄力 = 1，否则 Lerp(AttackHoldDamageScaleMin, Max, 强度)
	UFUNCTION(BlueprintPure, Category = "Attack|MeleeHold")
	float GetAttackChargeDamageMultiplier() const;

	// 蓄力冲刺倍率：无蓄力 = 1，否则 Lerp(AttackHoldSpeedScaleMin, Max, 强度)
	// 已接入 GetDashSpeedValue（冲刺时长恒定 → 速度倍率即近战冲刺距离倍率）；不参与 MaxWalkSpeed
	UFUNCTION(BlueprintPure, Category = "Attack|MeleeHold")
	float GetAttackChargeSpeedScale() const;

	UFUNCTION(BlueprintPure, Category = "Attack|MeleeHold")
	bool IsMeleeChargeActive() const;

	UFUNCTION(BlueprintPure, Category = "Attack|MeleeHold")
	bool IsAttackFullyCharged() const;

	// VFX 爬坡参数：从按下起算的整体进度 [0,1]（起播爬坡用；蓄力强度请用 GetAttackChargeScale）
	UFUNCTION(BlueprintPure, Category = "Attack|MeleeHold")
	float GetAttackChargePercent() const;

	// ---- BP 钩子（红发 BP 子类实现）----

	// 进入蓄力态：起播蓄力 VFX（起播瞬间建议给一个"点燃"脉冲）
	UFUNCTION(BlueprintImplementableEvent, DisplayName="OnAttackChargeBegin")
	void BP_OnAttackChargeBegin();

	// 蓄力态结束时同步通知蓝图（由 CancelAttackHold 在有蓄力状态时调用：打断 / 受击 / 击退 / 死亡 / 冲刺 / 释放 / 技能劫持）
	// 用途：停蓄力 VFX / 复位材质参数 / 清理残留的蓄力表现。时序上总在 BP_OnAttackChargeRelease、BP_OnUseChargeSkill 之前
	UFUNCTION(BlueprintImplementableEvent, DisplayName="OnCancelAttackHold")
	void BP_CancelAttackHold();

	// 满蓄瞬间：爆闪 + 色相偏移（震动已由 C++ 处理）
	UFUNCTION(BlueprintImplementableEvent, DisplayName="OnAttackFullyCharged")
	void BP_OnAttackFullyCharged();

	// 松开 → 旋风斩；ChargeScale 为蓄力强度 [0,1]，用于表现/位移强度，伤害已由 GetAttackDamage 结算
	UFUNCTION(BlueprintImplementableEvent, DisplayName="OnAttackChargeRelease")
	void BP_OnAttackChargeRelease(float ChargeScale);

	// 蓄力态按技能键
	UFUNCTION(BlueprintImplementableEvent, DisplayName="OnUseChargeSkill")
	void BP_OnUseChargeSkill(float ChargeScale);
#pragma endregion

	UPROPERTY(BlueprintReadOnly, Category = Animation)
	bool bMoving;
	
	
	UFUNCTION(BlueprintCallable, Category = View)
	void SetBlendPitch(float V);
	UFUNCTION(BlueprintCallable, Category = View)
	void SetBlendYaw(float V);
	UFUNCTION(BlueprintCallable, Category = View)
	void AddBlendYaw(float V);
	
	void AddViewYaw(const FInputActionValue& Value);
	UFUNCTION(BlueprintCallable, Category = View)
	void AddViewYaw(float AxisValue);
	UFUNCTION(BlueprintCallable, Category = View)
	void AddViewPitch(const FInputActionValue& Value);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = View)
	FVector2D ViewPitchRange = FVector2D(-50, 5);
	
	
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = Game)
	void PreReadyToStart();
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = Movement)
	float GetFallingTime();
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Character | Movement")
	virtual FVector GetDashDirection();

	virtual void OnWalkingOffLedge_Implementation(const FVector& PreviousFloorImpactNormal, const FVector& PreviousFloorContactNormal,
													const FVector& PreviousLocation, float TimeDelta) override;

	
	// 外形缩放部分
	UFUNCTION(BlueprintCallable, Category="Character | Outlook")
	void SetScale(const float targetValue);

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void LoadAbility();


	UFUNCTION(BlueprintCallable)
	void CameraOffset_BulletTime(float SustainTime, FVector CameraOffset = FVector(0), float GlobalTimeRate = 0.1f);

	UFUNCTION(BlueprintCallable)
	void OutOfControl(float SustainTime);

	UFUNCTION(BlueprintCallable, BlueprintPure)
	FVector GetDashSpeed();
	
#pragma region Animation
	UFUNCTION(BlueprintCallable, Category = Movement)
	void SetDead(const bool V);

	UFUNCTION(BlueprintCallable, Category = Movement)
	void SetHurt(const bool V, const float duration = 0.1f);
	
	UFUNCTION(BlueprintCallable, Category = Movement)
	void SetJumping(const bool V, float time = 0.2f);
	
	UFUNCTION(BlueprintCallable, Category = Movement)
	void SetFalling(const bool V);
	
	UFUNCTION(BlueprintCallable, Category = Anim)
	void SetDashing(const bool V);

	UFUNCTION(BlueprintCallable, Category = Anim)
	void SetAttackAnimToggle(const bool V);

	UFUNCTION(BlueprintCallable, Category = Anim)
	void SetAttackHolding(const bool V);

	UFUNCTION(BlueprintCallable, Category = Anim)
	void SetAttackFire(const bool V);
	
	UFUNCTION(BlueprintCallable, Category = Anim)
	void SetInAttackEffect(const bool V);
	
	UFUNCTION(BlueprintCallable, Category = Anim)
	void SetAttackStartup(const bool V);
	
	UFUNCTION(BlueprintCallable, Category = Anim)
	void SetMoving(const bool V);

	UFUNCTION(BlueprintCallable, Category = Anim)
	void EndNormalAttack();
#pragma endregion

	
#pragma region IFight_Interface
	virtual bool GetIsAttacking() override;
	virtual bool GetIsDefending() override;
	virtual bool CanAttack_Implementation() override;
	virtual bool IsAlive_Implementation() override;
	virtual FGameplayTagContainer GetOwnCamp_Implementation() const override;
	virtual FGameplayTagContainer GetEnemyCamp_Implementation() override;
	virtual AActor* GetTarget_Implementation() override;
	virtual void OnAttackHit_Implementation(AActor* Receiver) override;
	virtual void OnSkillHit_Implementation() override;
	virtual void PowerRepulsion_Implementation(float Power) override;
	virtual void OnBeAttacked_Invulnerable_Implementation() override;
	virtual void OnBeAttacked_Implementation(AActor* Maker, int InDamage, int& OutDamage, bool bForce) override;
	virtual int DamagePlus_Implementation(int InDamage, AActor* Receiver) override;
	virtual void OnAttackWeakPoint_Implementation(AActor* Receiver) override;
	virtual int OnDefendingHit_Implementation(int inValue) override;
	virtual void OnAttackHolding_Implementation() override;
	virtual void OnDefendingHitEffect_Implementation() override;
	virtual void OnAnimVulnerableBegin_Implementation() override;
	virtual void OnAnimVulnerableEnd_Implementation() override;
	virtual void OnAttackEffect_Implementation() override;
	virtual void OnAttackEffectBegin_Implementation() override;
	virtual void OnAttackEffectEnd_Implementation() override;
	virtual void OnPickGold_Implementation() override;
	virtual void OnSkillEffectBegin_Implementation() override;
	virtual void OnSkillEffectEnd_Implementation() override;
	virtual APawn* GetPawn_Implementation() override;
	virtual float GetAttackCD_Implementation() override;
	virtual int GetAttackDamage_Implementation() override;
	virtual FVector GetAttackRepel_Implementation() override;
	virtual void OnDie_Implementation() override;
#pragma endregion


	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void OnAttackRelease();
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void OnAttackHoldingRelease();

	UFUNCTION(BlueprintNativeEvent)
	void OnKillEnemy();
	
#pragma region Input
	
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void AddMovementInput(FVector WorldDirection, float ScaleValue = 1.0f, bool bForce = false) override;
	void Input_Move2D(const FInputActionValue& Value);
	void TryToAttack();
	void AttackRelease();
	void TryToJump();
	void JumpRelease();
	void Interact();

	UFUNCTION(BlueprintImplementableEvent, DisplayName="TryUseSkill")
	void BP_TryUseSkill();
	void TryUseSkill();

	/**
	 * 控制台调试命令（PIE 里按 ` 输入 DebugInteraction）：
	 * 打印自身 Interactor 与场上所有 ABaseNPC Interactable 的交互快照，
	 * 用于定位"换人后无法交互"卡在哪一环（状态/通道/占用/对话门控）。
	 */
	UFUNCTION(Exec, Category="PX|Debug")
	void DebugInteraction();
	
#pragma endregion

	bool IsProjectileNormalAttack() const;
	float GetAttackHoldMoveSpeedSub() const;
	void RefreshAttackHoldingMoveSpeed();
	void SetAnimPlayerPlaybackReversed(bool bReversed) const;

	UPROPERTY()
	TArray<TWeakObjectPtr<ABaseInteractableItem>> InteractableItems;
	void AddInteractableItem(ABaseInteractableItem* Item);
	void RemoveInteractableItem(ABaseInteractableItem* Item);

	/**
	 * Mountea 交互发起方（Overlap 版）：靠玩家胶囊体和 NPC 的 Box 重叠发现目标，
	 * 与 B_InteractionExample_Character 同一套做法。
	 * 胶囊的注册在 BeginPlay 里（必须早于 Super::BeginPlay，见 .cpp 注释），
	 * 唯一必须在蓝图里设的是 Safety Tracing Mode = None（构造默认从世界原点打射线，必失败）。
	 * InputAction.Interact 已绑到 Interact()，按键时把意图转给它即可。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interaction")
	TObjectPtr<UActorInteractorComponentOverlap> InteractorComponent;


	UFUNCTION(BlueprintNativeEvent)
	void OnLevelLoading(FGameplayTag Channel, const FDefaultEmptyMessage& Message);

	UFUNCTION(BlueprintNativeEvent)
	void OnLevelLoaded(FGameplayTag Channel, const FDefaultEmptyMessage& Message);

#pragma region Massage
	
	FGameplayMessageListenerHandle ListenerHandle_OnLevelLoading;
	FGameplayMessageListenerHandle ListenerHandle_OnLevelLoaded;
	
#pragma endregion


	UFUNCTION()
	void OnAttributeChanged(const FGameplayAttribute& Attribute, float  OldValue, float NewValue);

	UFUNCTION(BlueprintCallable, BlueprintPure)
	float GetDashSpeedValue();
	
	
};

inline bool ABasePXCharacter::CanAttack_Implementation()
{
	return !GetIsAttacking() && !bDashing && !bRepulsion &&	!bHurt && !bDead;
}

inline void ABasePXCharacter::SetBlendPitch(float V)
{
	CurBlendPitch = V;
}


inline void ABasePXCharacter::SetBlendYaw(float V)
{
	DeltaBlendYaw = 0;
	CurBlendYaw = V;
}

inline void ABasePXCharacter::AddBlendYaw(float V)
{
	// 瞄准期间视角锁死：横移增量暂存，松弓后由 Tick_SpriteRotation 归还
	if (bAimOverride)
	{
		PendingBlendYaw += V;
		return;
	}
	DeltaBlendYaw = -V;
	CurBlendYaw += V;
}



