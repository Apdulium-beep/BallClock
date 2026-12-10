package local.ballclock.controller;

import android.content.Context;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;
import java.nio.charset.StandardCharsets;
import java.security.KeyStore;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

/** Only the BallClock AP password; encrypted at rest, never put in diagnostics. */
final class ClockApCredentials {
    private static final String ALIAS="BallClock.AP.v2";
    private final Context app;
    ClockApCredentials(Context context){app=context.getApplicationContext();}
    private SecretKey key() throws Exception {
        KeyStore store=KeyStore.getInstance("AndroidKeyStore");store.load(null);
        if(store.containsAlias(ALIAS))return (SecretKey)store.getKey(ALIAS,null);
        KeyGenerator generator=KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES,"AndroidKeyStore");
        generator.init(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
        return generator.generateKey();
    }
    String load(){
        String encoded=app.getSharedPreferences("ap-credentials",Context.MODE_PRIVATE).getString("ciphertext","");
        if(encoded.isEmpty())return "";
        try{
            String[] parts=encoded.split(":",-1);if(parts.length!=2)return null;
            Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
            cipher.init(Cipher.DECRYPT_MODE,key(),new GCMParameterSpec(128,Base64.decode(parts[0],Base64.NO_WRAP)));
            String value=new String(cipher.doFinal(Base64.decode(parts[1],Base64.NO_WRAP)),StandardCharsets.UTF_8);
            return ApPasswordPolicy.valid(value)?value:null;
        }catch(Exception ignored){return null;} // Fail CLOSED; never retry a protected AP as open.
    }
    void save(String password) throws Exception {
        if(!ApPasswordPolicy.valid(password))throw new IllegalArgumentException("Invalid AP password");
        android.content.SharedPreferences.Editor edit=app.getSharedPreferences("ap-credentials",Context.MODE_PRIVATE).edit();
        if(password.isEmpty()){if(!edit.remove("ciphertext").commit())throw new IllegalStateException("Credential save failed");return;}
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");cipher.init(Cipher.ENCRYPT_MODE,key());
        String value=Base64.encodeToString(cipher.getIV(),Base64.NO_WRAP)+":"+Base64.encodeToString(cipher.doFinal(password.getBytes(StandardCharsets.UTF_8)),Base64.NO_WRAP);
        if(!edit.putString("ciphertext",value).commit())throw new IllegalStateException("Credential save failed");
    }
}
