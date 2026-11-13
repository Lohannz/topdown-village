#pragma once

// Interface que objetos interagiveis usam

class Interactable
{

public:
    virtual ~Interactable() = default;
    virtual bool canInteract() const {  return true;}
    virtual float holdDuration() const { return 0.0f;} // Instantaneo
    virtual const char * verb() const { return "usar";}
    
    virtual void onInteractStart() {}
    virtual void onInteractComplete()  = 0;
    virtual void onInteractCancel() {}
};
