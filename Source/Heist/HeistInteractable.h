#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "HeistInteractable.generated.h"

class AHeistPlayerController;

UINTERFACE(MinimalAPI)
class UHeistInteractable : public UInterface
{
	GENERATED_BODY()
};

/** Anything the player can use with the Interact key: NPCs, doors, objects. */
class HEIST_API IHeistInteractable
{
	GENERATED_BODY()

public:
	/** Text after the key hint, e.g. "Talk to Rosa". Empty hides the prompt. */
	virtual FText GetInteractPrompt(const AHeistPlayerController* PC) const = 0;
	/** False shows the prompt greyed out (e.g. "Locked"). */
	virtual bool CanInteract(const AHeistPlayerController* PC) const { return true; }
	virtual void Interact(AHeistPlayerController* PC) = 0;
	/** World-space point the prompt and the reach test use. */
	virtual FVector GetInteractLocation() const = 0;
	virtual FName GetInteractId() const { return NAME_None; }
};
