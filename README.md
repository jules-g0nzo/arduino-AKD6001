# arduino-AKD6001
An arduino nano project, to replace the original PIC processor.

We needed a 6mtr radio for part opf the UK packet radio reboot project. An AKD 6001 turned up.
But... The default power up channel is hard coded in these rigs. And this was not the channel we need.
Spectrum Comms used to supply custom parts for this. But this was decades ago. 

Could we reverse engineer the code and mod it?
The original processor was a PIC 16C42. This is an early gen EPROM based device. Production chips have no UV erase window, so are PTO.
To read them needs a period programmer. Which we don't have. And the probability is, the read protection bit would be set. After that we would need to find a black device to program, or mod the image for a 16F series chip.
Far too may "if's".

So decided to replace with something more obtainable.

Code written with chatGPT.

The code does have facility for channel stepping using the up-down buttons. And storing the set channel in eeprom. But this was not needed for our application, so this was commented out in the code.
No display support was added. But this should be pretty easy to add, replacing the original 2x7seg LEDs with a small OLED?

