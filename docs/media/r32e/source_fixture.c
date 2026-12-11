/* Meter fixture used only by the documentation gallery. */
int rear_native_source(void){return 1;}
void source_channel_peaks(unsigned channel,float peaks[2]){
 (void)channel;peaks[0]=.2f;peaks[1]=.25f;
}
