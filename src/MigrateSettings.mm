// JUCE looks up Standalone preferences by product name before creating the processor.
#import <Foundation/Foundation.h>
__attribute__((constructor)) static void migrateVolanteSettings() {
    @autoreleasepool {
        NSFileManager* fs = [NSFileManager defaultManager];
        NSURL* support = [[fs URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask] firstObject];
        if (support == nil) return;
        NSURL* current = [support URLByAppendingPathComponent:@"Volante.settings"];
        NSURL* legacy = [support URLByAppendingPathComponent:@"Volante Echo Study.settings"];
        if ([fs fileExistsAtPath:[current path]] || ![fs fileExistsAtPath:[legacy path]]) return;
        NSURL* temp = [support URLByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
        if ([fs copyItemAtURL:legacy toURL:temp error:nullptr]) {
            // Publishing a fully copied file leaves any concurrently created settings intact.
            [fs linkItemAtURL:temp toURL:current error:nullptr];
            [fs removeItemAtURL:temp error:nullptr];
        }
    }
}
