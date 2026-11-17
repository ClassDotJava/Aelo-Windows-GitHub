/** Modern non-interactive Keychain context. LGPL-2.1-only. */
#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#import <Security/Security.h>

void aurexaShopKeychainContext(CFMutableDictionaryRef query);

void aurexaShopKeychainContext(CFMutableDictionaryRef query)
{
    @autoreleasepool
    {
        LAContext* context = [[LAContext alloc] init];
        context.interactionNotAllowed = YES;
        CFDictionarySetValue(query, kSecUseAuthenticationContext, (CFTypeRef)context);
        [context release];
    }
}
