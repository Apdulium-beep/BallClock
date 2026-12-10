package local.ballclock.controller;
public final class ApPasswordPolicyTest {
    public static void main(String[] args){
        for(String value:new String[]{"","12345678"," exact+ & = password ",repeat('x',63)})if(!ApPasswordPolicy.valid(value))throw new AssertionError("Valid AP passphrase rejected");
        for(String value:new String[]{"short","1234567",repeat('x',64),"пароль123","1234567\n","1234567\0"})if(ApPasswordPolicy.valid(value))throw new AssertionError("Invalid AP passphrase accepted");
        if(ApPasswordPolicy.valid(null))throw new AssertionError("Null treated as open network");
        if(!ApPasswordPolicy.quote("a\\b\"c d").equals("\"a\\\\b\\\"c d\""))throw new AssertionError("Legacy Wi-Fi quoting corrupted");
        System.out.println("PASS: AP password empty/8/63 boundaries, significant spaces, ASCII/control safety and legacy Wi-Fi quoting.");
    }
    static String repeat(char c,int length){StringBuilder value=new StringBuilder();while(length-->0)value.append(c);return value.toString();}
}
